#include "AudioManager.h"
#include <BluetoothA2DPSink.h>
#include <arduinoFFT.h>
#include "esp_avrc_api.h"

// ========== Configuración ==========
static constexpr uint16_t SAMPLES = 512;
static constexpr uint16_t BUFFER_SIZE = SAMPLES * 2;
static constexpr uint8_t NUM_BANDS = NUM_BANDS_AUDIO;

// Bluetooth
static BluetoothA2DPSink a2dp_sink;
static uint8_t volumenAudio = 100;
static volatile bool conectadoBT = false;

// Buffer PCM circular
static int16_t audioBuffer[BUFFER_SIZE];
static volatile uint16_t head = 0;
static volatile uint16_t tail = 0;
static portMUX_TYPE bufferMux = portMUX_INITIALIZER_UNLOCKED;

// FFT
static double vReal[SAMPLES];
static double vImag[SAMPLES];
static ArduinoFFT<double> FFT(vReal, vImag, SAMPLES, 44100.0);

// Bandas
static float bandValues[NUM_BANDS];
static float bandSuavizado[NUM_BANDS];
static const float factorSuavizado = 0.3f;

// Control
static volatile bool analisisActivo = true;
static uint32_t lastPrint = 0;

// ========== Metadata ==========
static InfoPista infoPista = {"", "", "", "", "", "", 0, 0, 0, false, false, 0};
static portMUX_TYPE pistaMux = portMUX_INITIALIZER_UNLOCKED;
static volatile uint32_t ultimoAudioSignificativo = 0;

static uint32_t ultimoSongRecibido = 0;
static const uint32_t VENTANA_SONG_MS = 5000; // 5s: SONG| manda sobre AVRCP

// Buffer para formatear el log de AVRCP (no interfiere con infoPista)
static String avrcpTitulo = "";
static String avrcpArtista = "";
static String avrcpAlbum = "";
static uint32_t avrcpTrackNum = 0;
static uint32_t avrcpTotalTracks = 0;
static bool avrcpPendingPrint = false;
static uint32_t avrcpLastUpdate = 0;
static bool songReciente()
{
    return (millis() - ultimoSongRecibido) < VENTANA_SONG_MS;
}

// ========== Eventos de auto-fiesta ==========
static volatile bool flagMusicaIniciada = false;
static volatile bool flagMusicaDetenida = false;

// ========== Callback de audio ==========
static void on_audio_data(const uint8_t *data, uint32_t len)
{
    const int16_t *pcm = reinterpret_cast<const int16_t *>(data);
    uint32_t frames = len / 4;

    portENTER_CRITICAL(&bufferMux);
    for (uint32_t i = 0; i < frames; i++)
    {
        int16_t mono = (static_cast<int32_t>(pcm[i * 2]) +
                        static_cast<int32_t>(pcm[i * 2 + 1])) /
                       2;

        // Detección de audio significativo (sin FFT)
        // TODO: ajustar umbral según el volumen a probablemente 100
        if (abs(mono) > 100) // umbral: música normal supera ±1000
            ultimoAudioSignificativo = millis();

        uint16_t nextHead = (head + 1) % BUFFER_SIZE;
        if (nextHead != tail)
        {
            audioBuffer[head] = mono;
            head = nextHead;
        }
    }
    portEXIT_CRITICAL(&bufferMux);
}

// ========== Volumen ==========
void establecerVolumenAudio(uint8_t volumen)
{
    volumenAudio = constrain(volumen, 0, 100);
    a2dp_sink.set_volume(volumenAudio);
    Serial.printf("Volumen: %u\n", volumenAudio);
}

uint8_t obtenerVolumenAudio()
{
    return volumenAudio;
}

// ========== Conexión ==========
static void on_conn_state(esp_a2d_connection_state_t state, void *)
{
    if (state == ESP_A2D_CONNECTION_STATE_CONNECTED)
    {
        conectadoBT = true;
        establecerVolumenAudio(volumenAudio);
        Serial.println("BT conectado");
    }
    else if (state == ESP_A2D_CONNECTION_STATE_DISCONNECTED)
    {
        conectadoBT = false;
        Serial.println("BT desconectado");
    }
}

bool audioConectado()
{
    return conectadoBT;
}

// ========== Callback AVRCP metadata ==========
static void on_avrc_metadata(uint8_t id, const uint8_t *text)
{
    if (!text)
        return;

    String s = (const char *)text;

    // Acumular para log
    switch (id)
    {
    case ESP_AVRC_MD_ATTR_TITLE:
        avrcpTitulo = s;
        break;
    case ESP_AVRC_MD_ATTR_ARTIST:
        avrcpArtista = s;
        break;
    case ESP_AVRC_MD_ATTR_ALBUM:
        avrcpAlbum = s;
        break;
    case ESP_AVRC_MD_ATTR_TRACK_NUM:
        avrcpTrackNum = s.toInt();
        break;
    case ESP_AVRC_MD_ATTR_NUM_TRACKS:
        avrcpTotalTracks = s.toInt();
        break;
    }
    avrcpPendingPrint = true;
    avrcpLastUpdate = millis();

    // Merge en infoPista (sin songReciente, sin sobreescribir con vacío)
    portENTER_CRITICAL(&pistaMux);
    switch (id)
    {
    case ESP_AVRC_MD_ATTR_TITLE:
        if (s.length() > 0)
            infoPista.titulo = s;
        break;
    case ESP_AVRC_MD_ATTR_ARTIST:
        if (s.length() > 0)
            infoPista.artista = s;
        break;
    case ESP_AVRC_MD_ATTR_ALBUM:
        if (s.length() > 0)
            infoPista.album = s;
        break;
    case ESP_AVRC_MD_ATTR_PLAYING_TIME:
    {
        uint32_t ms = atol((const char *)text);
        // Solo aceptar AVRCP duration si no tenemos una ya
        // (SONG| tiene prioridad)
        if (ms > 0 && infoPista.duracionSegundos == 0)
        {
            uint32_t sec = ms / 1000;
            char buf[8];
            snprintf(buf, sizeof(buf), "%02u:%02u", sec / 60, sec % 60);
            infoPista.duracion = String(buf);
            infoPista.duracionSegundos = sec;
        }
        break;
    }
    }
    infoPista.valida = true;
    infoPista.ultimaActualizacion = millis();
    portEXIT_CRITICAL(&pistaMux);
}
// ========== Conversión de tiempo ==========
static uint32_t tiempoASegundos(const String &t)
{
    int idx = t.indexOf(':');
    if (idx < 0)
        return 0;
    uint32_t mm = t.substring(0, idx).toInt();
    uint32_t ss = t.substring(idx + 1).toInt();
    return mm * 60 + ss;
}

// ========== Parser de SONG| ==========
void notificarSongRecibido(const String &comando)
{
    // Formato: SONG|<titulo>|<artista>|<actual>|<total>|<package>
    if (!comando.startsWith("SONG|"))
        return;

    String payload = comando.substring(5); // quitar "SONG|"

    // Encontrar los separadores desde la derecha (por si el título tiene |)
    int sep[8];
    int numSep = 0;
    for (int i = payload.length() - 1; i >= 0 && numSep < 8; i--)
    {
        if (payload[i] == '|')
        {
            sep[numSep++] = i;
            if (numSep == 4)
                break; // solo necesitamos los últimos 4
        }
    }

    // Necesitamos al menos 4 separadores: titulo|artista|actual|total|package
    if (numSep < 4)
        return;

    int posPackage = sep[0];
    int posTotal = sep[1];
    int posActual = sep[2];
    int posArtista = sep[3];
    String newTitulo = payload.substring(0, posArtista);
    String newArtista = payload.substring(posArtista + 1, posActual);
    String newTiempoActual = payload.substring(posActual + 1, posTotal);
    String newDuracion = payload.substring(posTotal + 1, posPackage);
    String newFuente = payload.substring(posPackage + 1);

    uint32_t nuevaPos = newTiempoActual.length() > 0
                            ? tiempoASegundos(newTiempoActual)
                            : 99999;

    portENTER_CRITICAL(&pistaMux);

    // ---- Detección robusta de canción nueva ----
    bool esCancionNueva = false;
    if (newTitulo.length() > 0 && newTitulo != infoPista.titulo)
        esCancionNueva = true;
    else if (newArtista.length() > 0 && newArtista != infoPista.artista)
        esCancionNueva = true;
    else if (newDuracion.length() > 0 && newDuracion != "00:00" &&
             newDuracion != infoPista.duracion)
        esCancionNueva = true;
    else if (newFuente.length() > 0 && newFuente != infoPista.fuente)
        esCancionNueva = true;
    else if (nuevaPos < 3 && infoPista.posicionSegundos > 30)
        esCancionNueva = true; // posición volvió a 0 desde avanzada

    // Título y artista
    if (newTitulo.length() > 0)
        infoPista.titulo = newTitulo;
    if (newArtista.length() > 0)
        infoPista.artista = newArtista;

    // Duración
    if (newDuracion.length() > 0 && newDuracion != "00:00")
    {
        infoPista.duracion = newDuracion;
        infoPista.duracionSegundos = tiempoASegundos(newDuracion);
    }
    else if (esCancionNueva)
    {
        infoPista.duracion = "";
        infoPista.duracionSegundos = 0;
    }

    // Posición
    if (esCancionNueva)
    {
        // Canción nueva: reset SIEMPRE, aunque newTiempoActual esté vacío
        infoPista.posicionSegundos = (newTiempoActual.length() > 0)
                                         ? tiempoASegundos(newTiempoActual)
                                         : 0;
        infoPista.tiempoActual = (newTiempoActual.length() > 0)
                                     ? newTiempoActual
                                     : "00:00";
        infoPista.posicionMillisBase = millis();
    }
    else if (newTiempoActual.length() > 0)
    {
        // Misma canción, nueva posición (seek): actualizar
        infoPista.tiempoActual = newTiempoActual;
        infoPista.posicionSegundos = tiempoASegundos(newTiempoActual);
        infoPista.posicionMillisBase = millis();
    }

    if (newFuente.length() > 0)
        infoPista.fuente = newFuente;
    infoPista.ultimaActualizacion = millis();
    infoPista.valida = true;
    portEXIT_CRITICAL(&pistaMux);

    ultimoSongRecibido = millis();
}

// ========== Obtener copia thread-safe ==========
InfoPista obtenerInfoPista()
{
    InfoPista copia;
    portENTER_CRITICAL(&pistaMux);
    copia = infoPista;
    portEXIT_CRITICAL(&pistaMux);
    return copia;
}
void actualizarEstadoReproduccion(bool reproduciendo)
{
    portENTER_CRITICAL(&pistaMux);
    bool eraReprod = infoPista.reproduciendo;

    if (eraReprod && !reproduciendo)
    {
        // Pausa: congelar posición actual
        uint32_t delta = (millis() - infoPista.posicionMillisBase) / 1000;
        infoPista.posicionSegundos += delta;
        infoPista.posicionMillisBase = millis();
    }
    else if (!eraReprod && reproduciendo)
    {
        // Resume: resetear base
        infoPista.posicionMillisBase = millis();
    }

    infoPista.reproduciendo = reproduciendo;
    infoPista.ultimaActualizacion = millis();
    portEXIT_CRITICAL(&pistaMux);
}
// ========== Inicialización ==========
void iniciarAudio(const char *nombre)
{
    pinMode(17, OUTPUT);
    digitalWrite(17, LOW); // mutear ampli durante arranque
    delay(10);
    Serial.println("Audio: amp muteado durante init");

    i2s_config_t i2s_config = {
        .mode = (i2s_mode_t)(I2S_MODE_MASTER | I2S_MODE_TX),
        .sample_rate = 44100,
        .bits_per_sample = I2S_BITS_PER_SAMPLE_16BIT,
        .channel_format = I2S_CHANNEL_FMT_RIGHT_LEFT,
        .communication_format = I2S_COMM_FORMAT_STAND_I2S,
        .intr_alloc_flags = 0,
        .dma_buf_count = 8,
        .dma_buf_len = 64,
        .use_apll = true,
        .tx_desc_auto_clear = true};
    a2dp_sink.set_i2s_config(i2s_config);

    i2s_pin_config_t pin_config = {
        .mck_io_num = I2S_PIN_NO_CHANGE,
        .bck_io_num = 22,  // GPIO 22 → BCLK
        .ws_io_num = 21,   // GPIO 21 → LRC/WS
        .data_out_num = 4, // GPIO 4  → DIN
        .data_in_num = I2S_PIN_NO_CHANGE};
    a2dp_sink.set_pin_config(pin_config);

    a2dp_sink.set_mono_downmix(true);
    a2dp_sink.set_on_connection_state_changed(on_conn_state);
    a2dp_sink.set_stream_reader(on_audio_data, true);

    // --- Metadata por AVRCP (título, artista, álbum) ---
    a2dp_sink.set_avrc_metadata_callback(on_avrc_metadata);

    // --- Play/pause por AVRCP (apps externas) ---
    a2dp_sink.set_on_audio_state_changed(
        [](esp_a2d_audio_state_t state, void *ptr)
        {
            const char *nombre;
            switch (state)
            {
            case ESP_A2D_AUDIO_STATE_STARTED:
                nombre = "STARTED";
                break;
            case ESP_A2D_AUDIO_STATE_STOPPED:
                nombre = "STOPPED";
                break;
            case ESP_A2D_AUDIO_STATE_REMOTE_SUSPEND:
                nombre = "SUSPEND";
                break;
            default:
                nombre = "OTRO";
                break;
            }
            Serial.printf("A2DP state: %s\n", nombre);

            // ✅ PRIMERO: flags (son del stream real, no de la app)
            if (state == ESP_A2D_AUDIO_STATE_STARTED)
            {
                flagMusicaIniciada = true;
                flagMusicaDetenida = false;
            }
            else
            {
                flagMusicaDetenida = true;
            }

            // ✅ DESPUÉS: filtro solo para infoPista (metadata)
            /*
            if (songReciente())
                return; */
            bool nuevoEstado = (state == ESP_A2D_AUDIO_STATE_STARTED);
            portENTER_CRITICAL(&pistaMux);
            if (infoPista.reproduciendo && !nuevoEstado)
            {
                // Pausa: congelar
                uint32_t delta = (millis() - infoPista.posicionMillisBase) / 1000;
                infoPista.posicionSegundos += delta;
                infoPista.posicionMillisBase = millis();
            }
            else if (!infoPista.reproduciendo && nuevoEstado)
            {
                // Reanudar
                // Si la canción anterior estaba al final → reset (nueva canción sin SONG|)
                if (infoPista.duracionSegundos > 0 &&
                    infoPista.posicionSegundos >= infoPista.duracionSegundos - 2)
                {
                    infoPista.posicionSegundos = 0;
                    infoPista.duracionSegundos = 0;
                    infoPista.duracion = "";
                    infoPista.tiempoActual = "00:00";
                }
                infoPista.posicionMillisBase = millis();
            }
            infoPista.reproduciendo = nuevoEstado;
            infoPista.ultimaActualizacion = millis();
            portEXIT_CRITICAL(&pistaMux);
        });

    a2dp_sink.start(nombre);
    establecerVolumenAudio(volumenAudio);
    Serial.println("Audio A2DP iniciado (mono, FFT activo)");
}

// ========== APIs para consumir eventos de música ==========
bool consumirMusicaIniciada()
{
    portENTER_CRITICAL(&pistaMux);
    bool v = flagMusicaIniciada;
    flagMusicaIniciada = false;
    portEXIT_CRITICAL(&pistaMux);
    return v;
}

bool musicaDetenida()
{
    portENTER_CRITICAL(&pistaMux);
    bool v = flagMusicaDetenida;
    flagMusicaDetenida = false; // Opcional: limpiar bandera al leerla igual que la otra
    portEXIT_CRITICAL(&pistaMux);
    return v;
}
// ========== Análisis ==========
void activarAnalisisAudio(bool activo)
{
    analisisActivo = activo;
}

bool analisisAudioActivo()
{
    return analisisActivo;
}

const float *obtenerBandasAudio()
{
    return bandSuavizado;
}

// Devuelve true si se procesó una FFT nueva
bool actualizarBandasAudio()
{
    if (!analisisActivo)
        return false;

    int samplesCollected = 0;
    uint32_t inicio = millis();

    while (samplesCollected < SAMPLES && (millis() - inicio) < 20)
    {
        portENTER_CRITICAL(&bufferMux);
        bool hayDato = (head != tail);
        if (hayDato)
        {
            vReal[samplesCollected] = (double)audioBuffer[tail];
            vImag[samplesCollected] = 0.0;
            tail = (tail + 1) % BUFFER_SIZE;
        }
        portEXIT_CRITICAL(&bufferMux);

        if (hayDato)
            samplesCollected++;
        else
            delay(1);
    }

    if (samplesCollected < SAMPLES)
        return false;

    // 1. FFT
    FFT.windowing(FFT_WIN_TYP_HANN, FFT_FORWARD);
    FFT.compute(FFT_FORWARD);
    FFT.complexToMagnitude();

    // 2. maxVal para detección de silencio (max bin)
    double maxVal = 1.0;
    for (int i = 1; i < (SAMPLES / 2); i++)
    {
        if (vReal[i] > maxVal)
            maxVal = vReal[i];
    }

    if (maxVal < 10.0)
    {
        for (int i = 0; i < NUM_BANDS; i++)
            bandSuavizado[i] *= 0.9f;
        return true;
    }

    // 3. LIMPIAR bandValues ANTES de llenarlas
    for (int i = 0; i < NUM_BANDS; i++)
        bandValues[i] = 0;

    // 4. Llenar bandValues desde los bins
    for (int i = 1; i < (SAMPLES / 2); i++)
    {
        if (i <= 2)
            bandValues[0] += vReal[i];
        else if (i <= 4)
            bandValues[1] += vReal[i];
        else if (i <= 7)
            bandValues[2] += vReal[i];
        else if (i <= 11)
            bandValues[3] += vReal[i];
        else if (i <= 17)
            bandValues[4] += vReal[i];
        else if (i <= 25)
            bandValues[5] += vReal[i];
        else if (i <= 36)
            bandValues[6] += vReal[i];
        else if (i <= 50)
            bandValues[7] += vReal[i];
        else if (i <= 70)
            bandValues[8] += vReal[i];
        else if (i <= 98)
            bandValues[9] += vReal[i];
        else if (i <= 135)
            bandValues[10] += vReal[i];
        else
            bandValues[11] += vReal[i];
    }

    // 5. maxBand (max de las bandas YA llenas)
    double maxBand = 1.0;
    for (int i = 0; i < NUM_BANDS; i++)
    {
        if (bandValues[i] > maxBand)
            maxBand = bandValues[i];
    }

    // 6. Normalizar por maxBand + suavizar
    for (int i = 0; i < NUM_BANDS; i++)
    {
        double normalized = bandValues[i] / maxBand;
        bandSuavizado[i] = (normalized * factorSuavizado) +
                           (bandSuavizado[i] * (1.0f - factorSuavizado));
    }

    // 7. Print
    if (millis() - lastPrint > 500)
    {
        lastPrint = millis();
        for (int i = 0; i < NUM_BANDS; i++)
            Serial.printf("B%d:%.2f\t", i, bandSuavizado[i]);
        Serial.println();
    }

    return true;
}
bool musicaRealmenteDetenida()
{
    return (millis() - ultimoAudioSignificativo) > 4000; // 3s sin audio
}

void imprimirMetadataAVRCP()
{
    if (!avrcpPendingPrint)
        return;
    if (millis() - avrcpLastUpdate < 200)
        return; // esperar 200ms sin updates

    avrcpPendingPrint = false;

    Serial.printf("\n♪ %s\n", avrcpTitulo.c_str());
    Serial.printf("   %s", avrcpArtista.c_str());

    if (avrcpAlbum.length() > 0 && avrcpAlbum != avrcpTitulo)
        Serial.printf(" • %s", avrcpAlbum.c_str());

    if (avrcpTotalTracks > 0)
        Serial.printf(" [%u/%u]", avrcpTrackNum, avrcpTotalTracks);

    Serial.println();
}

void activarAmplificador()
{
    // El A2DP ya tiene el volumen correcto (seteado en iniciarAudio).
    // Solo desmuteamos el MAX98357. El pop del SD pin es mínimo.
    digitalWrite(17, HIGH);
    delay(5); // esperar que el ampli se estabilice
    Serial.println("Amplificador activo");
}

uint32_t obtenerPosicionActual()
{
    portENTER_CRITICAL(&pistaMux);
    InfoPista copia = infoPista;
    portEXIT_CRITICAL(&pistaMux);

    if (!copia.valida || copia.duracionSegundos == 0)
        return 0;

    uint32_t delta = copia.reproduciendo
                         ? (millis() - copia.posicionMillisBase) / 1000
                         : 0;

    uint32_t pos = copia.posicionSegundos + delta;
    if (pos > copia.duracionSegundos)
        pos = copia.duracionSegundos;
    return pos;
}
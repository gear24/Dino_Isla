#include "AudioManager.h"
#include <BluetoothA2DPSink.h>

static BluetoothA2DPSink a2dp_sink;

static void on_conn_state(esp_a2d_connection_state_t state, void *)
{
    if (state == ESP_A2D_CONNECTION_STATE_CONNECTED)
    {
        a2dp_sink.set_volume(80); // reafirma volumen tras conectar
        Serial.println("BT conectado");
    }
    else if (state == ESP_A2D_CONNECTION_STATE_DISCONNECTED)
    {
        Serial.println("BT desconectado");
    }
}


void iniciarAudio(const char* nombre)
{
    pinMode(17, OUTPUT);
    digitalWrite(17, HIGH);
    delay(10);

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
        .tx_desc_auto_clear = true
    };

    a2dp_sink.set_i2s_config(i2s_config);

    i2s_pin_config_t pin_config = {
        .mck_io_num = I2S_PIN_NO_CHANGE,
        .bck_io_num = 26,
        .ws_io_num = 32,
        .data_out_num = 33,
        .data_in_num = I2S_PIN_NO_CHANGE
    };

    a2dp_sink.set_pin_config(pin_config);
    a2dp_sink.set_mono_downmix(true);
    a2dp_sink.set_on_connection_state_changed(on_conn_state);

    a2dp_sink.start(nombre);
    a2dp_sink.set_volume(80);

    Serial.println("Audio A2DP iniciado en mono");
}

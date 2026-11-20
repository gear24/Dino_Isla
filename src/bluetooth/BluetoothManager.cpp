
#include "BluetoothManager.h"
#include "BluetoothSerial.h"

static BluetoothSerial SerialBT;
static bool clienteConectado = false;
static String nombreDino = "Dino";
static String bufferComando = "";

void iniciarBluetooth(const String &nombre)
{
    nombreDino = nombre;
    SerialBT.begin(nombre);
    Serial.println("¡Bluetooth activado! Esperando conexión...");
}

// Nueva función: llamar desde loop()
void actualizarEstadoBluetooth()
{
    bool conectadoAhora = SerialBT.hasClient();

    // Transición desconectado → conectado
    if (conectadoAhora && !clienteConectado)
    {
        SerialBT.println("HELLO|" + nombreDino);
        Serial.println("Cliente BT conectado, HELLO enviado");
    }
    // Transición conectado → desconectado
    else if (!conectadoAhora && clienteConectado)
    {
        Serial.println("Cliente BT desconectado");
    }

    clienteConectado = conectadoAhora;
}

bool bluetoothDisponible()
{
    // Procesar todos los chars disponibles
    while (SerialBT.available())
    {
        char c = SerialBT.read();
        if (c == '\n')
        {
            return true; // comando completo listo en bufferComando
        }
        else if (c != '\r') // ignorar CR
        {
            if (bufferComando.length() < 256) // límite de seguridad
                bufferComando += c;
        }
    }
    return false;
}

String leerComandoBluetooth()
{
    String comando = bufferComando;
    bufferComando = "";
    comando.trim();
    return comando;
}


void enviarBluetooth(const String &mensaje)
{
    SerialBT.println(mensaje);
}
bool bluetoothConectado()
{
    return clienteConectado;
}
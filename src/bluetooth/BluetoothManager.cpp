
#include "BluetoothManager.h"
#include "BluetoothSerial.h"

static BluetoothSerial SerialBT;

void iniciarBluetooth(const String& nombre)
{
    SerialBT.begin(nombre);
    SerialBT.println("HELLO|" + nombre);

    Serial.println("¡Bluetooth activado! Esperando conexión...");
}

bool bluetoothDisponible()
{
    return SerialBT.available() > 0;
}

String leerComandoBluetooth()
{
    String comando = SerialBT.readStringUntil('\n');
    comando.trim();
    return comando;
}

void enviarBluetooth(const String& mensaje)
{
    SerialBT.println(mensaje);
}

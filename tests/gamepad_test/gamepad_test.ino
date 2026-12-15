#include <Bluepad32.h>

ControllerPtr mando = nullptr;

void mandoConectado(ControllerPtr ctl)
{
    mando = ctl;

    Serial.println("MANDO CONECTADO");
    Serial.printf("Modelo: %s\n",
                  ctl->getModelName().c_str());
}

void mandoDesconectado(ControllerPtr ctl)
{
    mando = nullptr;
    Serial.println("MANDO DESCONECTADO");
}

void setup()
{
    Serial.begin(115200);

    Serial.printf("Version Bluepad32: %s\n",
                  BP32.firmwareVersion());

    BP32.setup(&mandoConectado, &mandoDesconectado);

    BP32.forgetBluetoothKeys();
    BP32.enableVirtualDevice(false);

    Serial.println("Esperando mando Xbox...");
}

void loop()
{
    bool datosNuevos = BP32.update();

    if (datosNuevos && mando != nullptr)
    {
        if (mando->isConnected() && mando->hasData())
        {
            Serial.printf(
                "Botones: 0x%04X | LX: %d | LY: %d\n",
                mando->buttons(),
                mando->axisX(),
                mando->axisY()
            );
        }
    }

    delay(1);
}
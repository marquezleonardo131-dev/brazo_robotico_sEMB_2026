
#include <Arduino.h>
#include "ServoMG995.h"

// GPIO, limite minimo, limite maximo, posicion inicial

ServoMG995 base   (13, 80, 100, 90);
ServoMG995 hombro (14, 80, 100, 90);
ServoMG995 codo   (25, 80, 100, 90);
ServoMG995 muneca (26, 80, 100, 90);
ServoMG995 giro   (32, 80, 100, 90);
ServoMG995 pinza  (33, 80, 100, 90);

void setup() {
    Serial.begin(115200);

    base.iniciar();

    Serial.println("Control de servomotores MG995");
    Serial.println("Sistema inicializado");
}

void loop() {
    base.moverGrados(85);

    Serial.printf("Angulo: %d | PWM: %d us\n",
                  base.obtenerAngulo(),
                  base.obtenerPWM());

    delay(2000);

    base.moverGrados(95);

    Serial.printf("Angulo: %d | PWM: %d us\n",
                  base.obtenerAngulo(),
                  base.obtenerPWM());

    delay(2000);

    base.moverPWM(1500);

    Serial.printf("Angulo: %d | PWM: %d us\n",
                  base.obtenerAngulo(),
                  base.obtenerPWM());

    delay(2000);
}

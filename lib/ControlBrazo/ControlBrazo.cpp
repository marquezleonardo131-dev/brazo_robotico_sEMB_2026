
#include "ControlBrazo.h"
#include "ServoMG995.h"

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/queue.h"

// ==========================================
// POSICIONES INICIALES
// ==========================================

const int POS_BASE   = 60;
const int POS_HOMBRO = 60;
const int POS_CODO   = 60;
const int POS_MUNECA = 60;
const int POS_GIRO   = 60;
const int POS_PINZA  = 60;

// ==========================================
// OBJETOS DE LOS SERVOMOTORES
// ==========================================

ServoMG995 base(
    13, 0, 120, POS_BASE, 950, 2050
);

ServoMG995 hombro(
    14, 0, 120, POS_HOMBRO, 950, 2050
);

ServoMG995 codo(
    25, 0, 120, POS_CODO, 950, 2050
);

ServoMG995 muneca(
    26, 0, 120, POS_MUNECA, 950, 2050
);

ServoMG995 giro(
    32, 0, 120, POS_GIRO, 950, 2050
);

ServoMG995 pinza(
    33, 0, 120, POS_PINZA, 950, 2050
);

// ==========================================
// CONFIGURACION DE LAS TAREAS
// ==========================================

const int PASO_PWM = 5;
const int INTERVALO_MS = 20;

enum TipoComando
{
    COMANDO_ANGULO,
    COMANDO_PWM
};

struct ComandoServo
{
    TipoComando tipo;
    int valor;
};

struct DatosServo
{
    ServoMG995* servo;
    const char* nombre;

    int anguloMin;
    int anguloMax;

    int pwmMin;
    int pwmMax;

    QueueHandle_t cola;
    TaskHandle_t tarea;
};

static DatosServo datos[TOTAL_SERVOS] = {
    {&base,   "BASE",   0, 120, 950, 2050, nullptr, nullptr},
    {&hombro, "HOMBRO", 0, 120, 950, 2050, nullptr, nullptr},
    {&codo,   "CODO",   0, 120, 950, 2050, nullptr, nullptr},
    {&muneca, "MUNECA", 0, 120, 950, 2050, nullptr, nullptr},
    {&giro,   "GIRO",   0, 120, 950, 2050, nullptr, nullptr},
    {&pinza,  "PINZA",  0, 120, 950, 2050, nullptr, nullptr}
};

static bool brazoIniciado = false;

// ==========================================
// REGISTRO SINCRONIZADO DE POSICIONES PWM
// ==========================================

static uint16_t posicionesPWM[TOTAL_SERVOS] = {
    0, 0, 0, 0, 0, 0
};

static portMUX_TYPE mutexPosiciones =
    portMUX_INITIALIZER_UNLOCKED;

static void actualizarPWM(
    int indice,
    uint16_t pulso
)
{
    portENTER_CRITICAL(&mutexPosiciones);

    posicionesPWM[indice] = pulso;

    portEXIT_CRITICAL(&mutexPosiciones);
}

// ==========================================
// CONVERSION DE COMANDOS
// ==========================================

static int obtenerObjetivo(
    DatosServo* d,
    ComandoServo comando
)
{
    int minimo = map(
        d->anguloMin, 0, 120,
        d->pwmMin, d->pwmMax
    );

    int maximo = map(
        d->anguloMax, 0, 120,
        d->pwmMin, d->pwmMax
    );

    if (comando.tipo == COMANDO_ANGULO)
    {
        int angulo = constrain(
            comando.valor,
            d->anguloMin,
            d->anguloMax
        );

        return map(
            angulo, 0, 120,
            d->pwmMin, d->pwmMax
        );
    }

    return constrain(
        comando.valor,
        minimo,
        maximo
    );
}

// ==========================================
// TAREA GENERICA PARA CADA SERVO
// ==========================================

static void tareaServo(void* parametro)
{
    DatosServo* d =
        static_cast<DatosServo*>(parametro);

    ComandoServo comando;

    int indice = static_cast<int>(d - datos);

    int actual = d->servo->obtenerPWM();
    int objetivo = actual;

    actualizarPWM(indice, actual);

    for (;;)
    {
        // Esperar una instruccion nueva
        if (actual == objetivo)
        {
            if (xQueueReceive(
                d->cola,
                &comando,
                portMAX_DELAY
            ) == pdTRUE)
            {
                objetivo = obtenerObjetivo(
                    d, comando
                );
            }
        }

        TickType_t tiempoAnterior =
            xTaskGetTickCount();

        // Movimiento progresivo
        while (actual != objetivo)
        {
            // Comprobar si llego una nueva orden
            if (xQueueReceive(
                d->cola,
                &comando,
                0
            ) == pdTRUE)
            {
                objetivo = obtenerObjetivo(
                    d, comando
                );
            }

            if (actual < objetivo)
            {
                actual += PASO_PWM;

                if (actual > objetivo)
                    actual = objetivo;
            }
            else if (actual > objetivo)
            {
                actual -= PASO_PWM;

                if (actual < objetivo)
                    actual = objetivo;
            }

            d->servo->moverPWM(actual);

            actual = d->servo->obtenerPWM();
            
            actualizarPWM(indice, actual);
            
            vTaskDelayUntil(
                &tiempoAnterior,
                pdMS_TO_TICKS(INTERVALO_MS)
            );
        }

        Serial.printf(
            "%s | Objetivo PWM: %d us | "
            "Angulo estimado: %d grados\n",
            d->nombre,
            actual,
            d->servo->obtenerAngulo()
        );
    }
}

// ==========================================
// INICIALIZAR EL BRAZO
// ==========================================

bool iniciarBrazo()
{
    if (brazoIniciado)
        return true;

    for (int i = 0; i < TOTAL_SERVOS; i++)
    {
        datos[i].cola = xQueueCreate(
            1,
            sizeof(ComandoServo)
        );

        if (datos[i].cola == nullptr)
        {
            Serial.printf(
                "Error creando cola: %s\n",
                datos[i].nombre
            );

            return false;
        }

        datos[i].servo->iniciar();

        if (!datos[i].servo->estaActivo())
        {
            Serial.printf(
                "Error iniciando servo: %s\n",
                datos[i].nombre
            );

            return false;
        }

        actualizarPWM(
        i,
        datos[i].servo->obtenerPWM()
        );

        BaseType_t resultado = xTaskCreate(
            tareaServo,
            datos[i].nombre,
            4096,
            &datos[i],
            1,
            &datos[i].tarea
        );

        if (resultado != pdPASS)
        {
            Serial.printf(
                "Error creando tarea: %s\n",
                datos[i].nombre
            );

            return false;
        }

        Serial.printf(
            "Servo y tarea iniciados: %s\n",
            datos[i].nombre
        );

        // Arranque escalonado
        vTaskDelay(pdMS_TO_TICKS(1000));
    }

    brazoIniciado = true;

    return true;
}

// ==========================================
// INTERFAZ PARA EL JOYSTICK
// ==========================================

bool enviarAngulo(
    Articulacion servo,
    int angulo
)
{
    if (!brazoIniciado ||
        servo >= TOTAL_SERVOS)
    {
        return false;
    }

    ComandoServo comando = {
        COMANDO_ANGULO,
        angulo
    };

    return xQueueOverwrite(
        datos[servo].cola,
        &comando
    ) == pdPASS;
}

bool enviarPWM(
    Articulacion servo,
    int pulso
)
{
    if (!brazoIniciado ||
        servo >= TOTAL_SERVOS)
    {
        return false;
    }

    ComandoServo comando = {
        COMANDO_PWM,
        pulso
    };

    return xQueueOverwrite(
        datos[servo].cola,
        &comando
    ) == pdPASS;
}

// ==========================================
// CONSULTAR PWM DE UN SERVOMOTOR
// ==========================================

int obtenerPWMActual(Articulacion servo)
{
    if (!brazoIniciado ||
        servo >= TOTAL_SERVOS)
    {
        return -1;
    }

    portENTER_CRITICAL(&mutexPosiciones);

    int pulso = posicionesPWM[servo];

    portEXIT_CRITICAL(&mutexPosiciones);

    return pulso;
}

// ==========================================
// CONSULTAR PWM DE TODOS LOS SERVOMOTORES
// ==========================================

bool obtenerPosicionesPWM(
    uint16_t posiciones[TOTAL_SERVOS]
)
{
    if (!brazoIniciado ||
        posiciones == nullptr)
    {
        return false;
    }

    portENTER_CRITICAL(&mutexPosiciones);

    for (int i = 0; i < TOTAL_SERVOS; i++)
    {
        posiciones[i] = posicionesPWM[i];
    }

    portEXIT_CRITICAL(&mutexPosiciones);

    return true;
}

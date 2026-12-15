
#include <Arduino.h>
#include "ControlBrazo.h"
#include "Rutinas.h"

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

void sincronizarPosiciones();

// ==========================================
// CONFIGURACION DEL CONTROL MANUAL
// ==========================================

const int PASO_ANGULO = 1;

// Posiciones HOME previamente comprobadas
const int posicionesHome[TOTAL_SERVOS] = {
    60,  // Base
    60,  // Hombro
    60,  // Codo
    60,  // Muneca
    60,  // Giro
    60   // Pinza
};

// Limites individuales de movimiento
const int limitesMin[TOTAL_SERVOS] = {
    0, 0, 0, 0, 0, 0
};

const int limitesMax[TOTAL_SERVOS] = {
    120, 120, 120, 120, 120, 120
};

// Posiciones solicitadas
int posiciones[TOTAL_SERVOS];

// Servo seleccionado inicialmente
Articulacion seleccionado = BASE;

const char* nombres[TOTAL_SERVOS] = {
    "BASE",
    "HOMBRO",
    "CODO",
    "MUNECA",
    "GIRO",
    "PINZA"
};

// ==========================================
// MOSTRAR MENU
// ==========================================

void mostrarMenu()
{
    Serial.println();
    Serial.println("============================");
    Serial.println("CONTROL MANUAL DEL BRAZO");
    Serial.println("============================");

    Serial.println("1 - BASE");
    Serial.println("2 - HOMBRO");
    Serial.println("3 - CODO");
    Serial.println("4 - MUNECA");
    Serial.println("5 - GIRO");
    Serial.println("6 - PINZA");

    Serial.println("Flecha izquierda: -1 grado");
    Serial.println("Flecha derecha:   +1 grado");

    Serial.println("A - Disminuir angulo");
    Serial.println("D - Aumentar angulo");

    Serial.println("H - HOME del servo seleccionado");
    Serial.println("S - Mostrar posiciones");
    Serial.println("M - Mostrar menu");
    Serial.println("V - Mostrar PWM actuales");
    Serial.println("R - Iniciar / finalizar grabacion");
    Serial.println("G - Mostrar rutina grabada");
    Serial.println("P - Reproducir rutina");
    Serial.println("X - Cancelar reproduccion");

    Serial.println("============================");
}

// ==========================================
// MOSTRAR POSICIONES
// ==========================================

void mostrarPosiciones()
{
    Serial.println();
    Serial.println("POSICIONES SOLICITADAS");

    for (int i = 0; i < TOTAL_SERVOS; i++)
    {
        Serial.printf(
            "%s: %d grados %s\n",
            nombres[i],
            posiciones[i],
            i == seleccionado ? "<-- SELECCIONADO" : ""
        );
    }
}

// ==========================================
// MOVER SERVO SELECCIONADO
// ==========================================

void moverSeleccionado(int incremento)
{
    if (estaReproduciendo())
    {
    Serial.println("REPRODUCCION EN CURSO");
    return;
    }
    int indice = static_cast<int>(seleccionado);

    int objetivo = constrain(
        posiciones[indice] + incremento,
        limitesMin[indice],
        limitesMax[indice]
    );

    if (enviarAngulo(seleccionado, objetivo))
    {
        posiciones[indice] = objetivo;

        Serial.printf(
            "%s | Objetivo: %d grados\n",
            nombres[indice],
            objetivo
        );
    }
    else
    {
        Serial.println("ERROR ENVIANDO COMANDO");
    }
}

// ==========================================
// REGRESAR A HOME
// ==========================================

void regresarHome()
{
    int indice = static_cast<int>(seleccionado);

    if (enviarAngulo(
        seleccionado,
        posicionesHome[indice]
    ))
    {
        posiciones[indice] = posicionesHome[indice];

        Serial.printf(
            "%s | HOME: %d grados\n",
            nombres[indice],
            posiciones[indice]
        );
    }
}

void mostrarPosicionesPWM()
{
    uint16_t pwm[TOTAL_SERVOS];

    if (!obtenerPosicionesPWM(pwm))
    {
        Serial.println("ERROR LEYENDO PWM");
        return;
    }

    Serial.println();
    Serial.println("========================");
    Serial.println("PWM ACTUALES DEL BRAZO");
    Serial.println("========================");

    for (int i = 0; i < TOTAL_SERVOS; i++)
    {
        Serial.printf(
            "%s | PWM: %u us\n",
            nombres[i],
            static_cast<unsigned>(pwm[i])
        );
    }

    Serial.println("========================");
}

// ==========================================
// PROCESAR TECLAS
// ==========================================

void procesarTecla(char tecla)
{
    // Seleccionar servo del 1 al 6
    if (tecla >= '1' && tecla <= '6')
    {
        seleccionado =
            static_cast<Articulacion>(tecla - '1');

        Serial.printf(
            "SERVO SELECCIONADO: %s | %d grados\n",
            nombres[seleccionado],
            posiciones[seleccionado]
        );

        return;
    }

    switch (tecla)
    {
        case 'a':
        case 'A':
            moverSeleccionado(-PASO_ANGULO);
            break;

        case 'd':
        case 'D':
            moverSeleccionado(PASO_ANGULO);
            break;

        case 'h':
        case 'H':
            regresarHome();
            break;

        case 's':
        case 'S':
            mostrarPosiciones();
            break;

        case 'm':
        case 'M':
            mostrarMenu();
            break;

        case 'v':
        case 'V':
        mostrarPosicionesPWM();
        break;

        case 'r':
        case 'R':
        if (estaGrabando())
        {
            detenerGrabacion();
        }
        else
        {
            iniciarGrabacion();
        }
        break;

        case 'g':
        case 'G':
        mostrarRutina();
        break;

        case 'p':
        case 'P':
        reproducirRutina();
        break;

        case 'x':
        case 'X':
        if (cancelarReproduccion())
        {
        sincronizarPosiciones();
        }
        break;

        default:
            break;
    }
}

void sincronizarPosiciones()
{
    uint16_t pwm[TOTAL_SERVOS];

    if (!obtenerPosicionesPWM(pwm))
        return;

    for (int i = 0; i < TOTAL_SERVOS; i++)
    {
        posiciones[i] = constrain(
            ((int)pwm[i] - 950) * 120 + 550,
            0,
            132000
        ) / 1100;
    }

    Serial.println("POSICIONES SINCRONIZADAS");
}
// ==========================================
// TAREA DE RECEPCION DEL TECLADO
// ==========================================

void tareaTeclado(void* parametro)
{
    int estado = 0;

    unsigned long ultimoCaracter = 0;
    bool reproduccionAnterior = false;

    for (;;)
    {
        bool reproduccionActual = estaReproduciendo();

    if (reproduccionAnterior && !reproduccionActual)
    {
    sincronizarPosiciones();
    }

    reproduccionAnterior = reproduccionActual;
        // Reiniciar secuencia incompleta
        if (estado != 0 &&
            millis() - ultimoCaracter > 200)
        {
            estado = 0;
        }

        while (Serial.available() > 0)
        {
            char tecla = Serial.read();

            ultimoCaracter = millis();

            // Inicio de secuencia de flecha
            if (tecla == 27)
            {
                estado = 1;
                continue;
            }

            // Segundo caracter de la secuencia
            if (estado == 1)
            {
                if (tecla == '[' || tecla == 'O')
                {
                    estado = 2;
                }
                else
                {
                    estado = 0;
                }

                continue;
            }

            // Identificar flecha
            if (estado == 2)
            {
                if (tecla == 'D')
                {
                    // Flecha izquierda
                    moverSeleccionado(-PASO_ANGULO);
                }
                else if (tecla == 'C')
                {
                    // Flecha derecha
                    moverSeleccionado(PASO_ANGULO);
                }

                estado = 0;
                continue;
            }

            procesarTecla(tecla);
        }

        vTaskDelay(pdMS_TO_TICKS(10));
    }
}

// ==========================================
// CONFIGURACION INICIAL
// ==========================================

void setup()
{
    Serial.begin(115200);

    Serial.println("BRAZO ROBOTICO FREERTOS");

    for (int i = 0; i < TOTAL_SERVOS; i++)
    {
        posiciones[i] = posicionesHome[i];
    }

    if (!iniciarBrazo())
    {
        Serial.println("ERROR AL INICIAR BRAZO");
        return;
    }
    if (!iniciarRutinas())
    {
    Serial.println("ERROR INICIANDO RUTINAS");
    return;
    }
    // Recuperar rutina almacenada permanentemente
    cargarRutinaNVS();
    mostrarMenu();
    mostrarPosiciones();

    BaseType_t resultado = xTaskCreate(
        tareaTeclado,
        "TECLADO",
        4096,
        nullptr,
        1,
        nullptr
    );

    if (resultado != pdPASS)
    {
        Serial.println("ERROR CREANDO TAREA TECLADO");
    }
}

// ==========================================
// PROGRAMA PRINCIPAL
// ==========================================

void loop()
{
    vTaskDelay(pdMS_TO_TICKS(1000));
}

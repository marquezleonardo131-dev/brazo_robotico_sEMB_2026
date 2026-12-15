#include "ControlJoystick.h"
#include "ControlBrazo.h"
#include "Rutinas.h"

#include <Bluepad32.h>
#include <math.h>

// ==========================================
// CONFIGURACION DEL JOYSTICK
// ==========================================

static ControllerPtr mando = nullptr;

static EstadoSistema estadoActual = MANUAL;

static constexpr int ZONA_MUERTA = 100;
static constexpr int ZONA_MUERTA_GATILLO = 50;

static constexpr uint32_t INTERVALO_CONTROL = 20;
static constexpr uint32_t TIMEOUT_MANDO = 500;
static constexpr uint32_t TIMEOUT_AUTOMATICO = 3000;

static constexpr float PASO_MAXIMO_PWM = 5.0f;

static constexpr uint8_t DPAD_ARRIBA = 0x01;
static constexpr uint8_t DPAD_ABAJO = 0x02;
static constexpr uint8_t DPAD_DERECHA = 0x04;
static constexpr uint8_t DPAD_IZQUIERDA = 0x08;

// Limites de cada articulacion
static const int pwmMin[TOTAL_SERVOS] = {
    950, 950, 950, 950, 950, 950
};

static const int pwmMax[TOTAL_SERVOS] = {
    2050, 2050, 2050, 2050, 2050, 1591
};

// Sentido de movimiento de cada servo
static const int sentido[TOTAL_SERVOS] = {
    1, 1, 1, 1, 1, 1
};

static float acumulador[TOTAL_SERVOS] = {};
static bool servoEnMovimiento[TOTAL_SERVOS] = {};
static uint8_t crucetaAnterior = 0;
static bool botonYAnterior = false;

static const int posicionesHome[TOTAL_SERVOS] = {
    60, 60, 60, 60, 60, 60
};
static bool mandoHabilitado = false;
static bool datosRecibidos = false;
static bool timeoutActivo = false;

static uint32_t ultimoControl = 0;
static uint32_t ultimoDato = 0;

// ==========================================
// DETENER MOVIMIENTOS
// ==========================================

static void detenerMovimientos()
{
    uint16_t posiciones[TOTAL_SERVOS];

    if (obtenerPosicionesPWM(posiciones))
    {
        for (int i = 0; i < TOTAL_SERVOS; i++)
        {
            enviarPWM(
                static_cast<Articulacion>(i),
                posiciones[i]
            );

            acumulador[i] = 0.0f;
            servoEnMovimiento[i] = false;
        }
    }
}

// ==========================================
// FINALIZAR MODO AUTOMATICO
// ==========================================

static void finalizarModoAutomatico()
{
    if (estaReproduciendo())
    {
        cancelarReproduccion();
    }

    detenerMovimientos();

    if (estaGrabando())
    {
        detenerGrabacion();
    }

    estadoActual = MANUAL;
}

// ==========================================
// CAMBIO DE ESTADO
// ==========================================

static void cambiarEstado(EstadoSistema nuevoEstado)
{
    if (estadoActual == nuevoEstado)
        return;

    finalizarModoAutomatico();

    switch (nuevoEstado)
    {
        case MANUAL:

            Serial.println("MODO MANUAL");
            break;

        case AUTO_SELECCION:

            estadoActual = AUTO_SELECCION;

            Serial.println("MODO AUTOMATICO");
            Serial.println("IZQUIERDA: GRABACION");
            Serial.println("DERECHA: REPRODUCCION");
            Serial.println("ABAJO: MANUAL");

            break;

        case AUTO_GRABACION:

            if (iniciarGrabacion())
            {
                estadoActual = AUTO_GRABACION;

                Serial.println("GRABACION INICIADA");
                Serial.println("ABAJO: FINALIZAR");
            }

            break;

        case AUTO_EJECUCION:

            if (reproducirRutina())
            {
                estadoActual = AUTO_EJECUCION;

                Serial.println("REPRODUCCION INICIADA");
                Serial.println("ABAJO: CANCELAR");
            }

            break;
    }
}

// ==========================================
// REGRESAR A POSICION HOME
// ==========================================

static void regresarHome()
{
    // Cancelar reproduccion o finalizar grabacion
    finalizarModoAutomatico();

    Serial.println("========================");
    Serial.println("REGRESANDO A POSICION HOME");
    Serial.println("========================");

    for (int i = 0; i < TOTAL_SERVOS; i++)
    {
        enviarAngulo(
            static_cast<Articulacion>(i),
            posicionesHome[i]
        );
    }

    estadoActual = MANUAL;
}
// ==========================================
// CONEXION BLUETOOTH
// ==========================================

static void mandoConectado(ControllerPtr ctl)
{
    Serial.println("[DEBUG] CALLBACK CONEXION");

    if (ctl == nullptr)
        return;

    Serial.printf(
        "[DEBUG] isGamepad: %d | isConnected: %d\n",
        ctl->isGamepad(),
        ctl->isConnected()
    );

    if (mando != nullptr)
        return;

    mando = ctl;

    mandoHabilitado = false;
    datosRecibidos = false;
    botonYAnterior = false;
    crucetaAnterior = 0;

    ultimoDato = millis();
    ultimoControl = millis();

    estadoActual = MANUAL;

    Serial.println("MANDO BLUETOOTH CONECTADO");

    Serial.printf(
        "Modelo: %s\n",
        ctl->getModelName().c_str()
    );

    Serial.println("Esperando datos del Xbox...");
    Serial.println("Libera los controles para comenzar");
}

// ==========================================
// DESCONEXION BLUETOOTH
// ==========================================

static void mandoDesconectado(ControllerPtr ctl)
{
    if (ctl != mando)
        return;

    mando = nullptr;

    mandoHabilitado = false;
    datosRecibidos = false;
    botonYAnterior = false;
    crucetaAnterior = 0;

    finalizarModoAutomatico();

    Serial.println("MANDO DESCONECTADO");
    Serial.println("MOVIMIENTOS DETENIDOS");
}

// ==========================================
// COMPROBAR CONTROLES EN REPOSO
// ==========================================

static bool controlesEnReposo()
{
    return
        abs(mando->axisX()) <= ZONA_MUERTA &&
        abs(mando->axisY()) <= ZONA_MUERTA &&
        abs(mando->axisRX()) <= ZONA_MUERTA &&
        abs(mando->axisRY()) <= ZONA_MUERTA &&
        mando->brake() <= ZONA_MUERTA_GATILLO &&
        mando->throttle() <= ZONA_MUERTA_GATILLO &&
        mando->dpad() == 0;
}

// ==========================================
// PROCESAR CRUCETA
// ==========================================

static void procesarCruceta()
{
    uint8_t cruceta = mando->dpad();

    uint8_t pulsados = cruceta & ~crucetaAnterior;

    crucetaAnterior = cruceta;

    // ABAJO: detener, guardar o cancelar
    if (pulsados & DPAD_ABAJO)
    {
        cambiarEstado(MANUAL);
        return;
    }

    switch (estadoActual)
    {
        case MANUAL:

            if (pulsados == DPAD_ARRIBA)
            {
                cambiarEstado(AUTO_SELECCION);
            }

            break;

        case AUTO_SELECCION:

            if (pulsados == DPAD_IZQUIERDA)
            {
                cambiarEstado(AUTO_GRABACION);
            }
            else if (pulsados == DPAD_DERECHA)
            {
                cambiarEstado(AUTO_EJECUCION);
            }

            break;

        case AUTO_GRABACION:

            // Ignorar otras direcciones durante
            // la grabacion.
            break;

        case AUTO_EJECUCION:

            // Ignorar otras direcciones durante
            // la reproduccion.
            break;
    }
}

// ==========================================
// NORMALIZAR EJES ANALOGICOS
// ==========================================

static float normalizarEje(int valor)
{
    if (abs(valor) <= ZONA_MUERTA)
        return 0.0f;

    int limite = valor < 0 ? 512 : 511;

    float intensidad =
        static_cast<float>(
            abs(valor) - ZONA_MUERTA
        ) / (limite - ZONA_MUERTA);

    intensidad = constrain(
        intensidad, 0.0f, 1.0f
    );

    return valor < 0 ? -intensidad : intensidad;
}

// ==========================================
// NORMALIZAR GATILLOS
// ==========================================

static float normalizarGatillo(int valor)
{
    if (valor <= ZONA_MUERTA_GATILLO)
        return 0.0f;

    float intensidad =
        static_cast<float>(
            valor - ZONA_MUERTA_GATILLO
        ) / (1023 - ZONA_MUERTA_GATILLO);

    return constrain(
        intensidad, 0.0f, 1.0f
    );
}

// ==========================================
// MOVIMIENTO PROPORCIONAL
// ==========================================

static void moverServo(
    Articulacion servo,
    float intensidad,
    float factorVelocidad
)
{
    int actual = obtenerPWMActual(servo);

    if (actual < 0)
        return;

    if (intensidad == 0.0f)
    {
        acumulador[servo] = 0.0f;

        if (servoEnMovimiento[servo])
        {
            if (enviarPWM(servo, actual))
            {
                servoEnMovimiento[servo] = false;
            }
        }

        return;
    }

    acumulador[servo] +=
        intensidad *
        factorVelocidad *
        PASO_MAXIMO_PWM *
        sentido[servo];

    int incremento =
        static_cast<int>(acumulador[servo]);

    if (incremento == 0)
        return;

    acumulador[servo] -= incremento;

    int objetivo = constrain(
        actual + incremento,
        pwmMin[servo],
        pwmMax[servo]
    );

   if (objetivo != actual)
{
    if (enviarPWM(servo, objetivo))
    {
        servoEnMovimiento[servo] = true;
    }
}
{
    bool enviado = enviarPWM(servo, objetivo);

    Serial.printf(
        "[JOYSTICK -> TAREA] Servo: %d | "
        "Intensidad: %.2f | "
        "Actual: %d | Objetivo: %d | "
        "Cola: %s\n",
        static_cast<int>(servo),
        intensidad,
        actual,
        objetivo,
        enviado ? "OK" : "ERROR"
    );

    if (enviado)
    {
        servoEnMovimiento[servo] = true;
    }
}
}

// ==========================================
// CONTROL MANUAL HIBRIDO
// ==========================================

static void controlManual()
{
    bool modoOrientacion = mando->l1();
    bool modoPrecision = mando->r1();

    float factorVelocidad =
        modoPrecision ? 0.25f : 1.0f;

    float velocidades[TOTAL_SERVOS] = {};

    if (modoOrientacion)
    {
        velocidades[MUNECA] =
            normalizarEje(mando->axisY());

        velocidades[GIRO] =
            normalizarEje(mando->axisRX());
    }
    else
    {
        velocidades[BASE] =
            normalizarEje(mando->axisX());

        velocidades[HOMBRO] =
            normalizarEje(mando->axisY());

        velocidades[CODO] =
            normalizarEje(mando->axisRY());
    }

    // Control independiente de la pinza

    float LT = normalizarGatillo(mando->brake());
    float RT = normalizarGatillo(mando->throttle());

    if (LT > 0.0f && RT == 0.0f)
    {
        velocidades[PINZA] = LT;
    }
    else if (RT > 0.0f && LT == 0.0f)
    {
        velocidades[PINZA] = -RT;
    }

    // Si ambos gatillos se presionan,
    // la velocidad de la pinza permanece en cero.

    for (int i = 0; i < TOTAL_SERVOS; i++)
    {
        moverServo(
            static_cast<Articulacion>(i),
            velocidades[i],
            factorVelocidad
        );
    }
}

// ==========================================
// INICIALIZACION
// ==========================================

void iniciarJoystick()
{
    BP32.setup(
        &mandoConectado,
        &mandoDesconectado,
        true
    );

    BP32.enableVirtualDevice(false);

    Serial.println("CONTROL JOYSTICK INICIADO");
    Serial.println("Esperando mando Xbox...");
}

// ==========================================
// ACTUALIZACION DEL JOYSTICK
// ==========================================

void actualizarJoystick()
{
    bool datosNuevos = BP32.update();

    if (mando == nullptr || !mando->isConnected())
    {
        timeoutActivo = false;
        return;
    }

    uint32_t ahora = millis();

    // ==========================================
    // RECEPCION DE DATOS BLUETOOTH
    // ==========================================

    if (datosNuevos && mando->hasData())
    {
        if (!mando->isGamepad())
        {
            finalizarModoAutomatico();

            mandoHabilitado = false;
            datosRecibidos = false;
            timeoutActivo = false;
            mando = nullptr;

            Serial.println("DISPOSITIVO NO COMPATIBLE");
            return;
        }

        if (!datosRecibidos)
        {
            Serial.println("MANDO XBOX RECONOCIDO");
        }

        ultimoDato = ahora;
        datosRecibidos = true;

        // ==========================================
        // HABILITACION INICIAL
        // ==========================================

        if (!mandoHabilitado)
        {
            if (controlesEnReposo())
            {
                mandoHabilitado = true;
                timeoutActivo = false;

                crucetaAnterior = 0;
                ultimoControl = ahora;

                estadoActual = MANUAL;

                Serial.println("CONTROL HABILITADO");
                Serial.println("MODO MANUAL");
            }

            return;
        }

        // ==========================================
        // RECUPERACION DESPUES DE TIMEOUT
        // ==========================================

        if (timeoutActivo)
        {
            // Permitir cancelar o finalizar con ABAJO
            if (mando->dpad() & DPAD_ABAJO)
            {
                cambiarEstado(MANUAL);
            }

            // Exigir controles en reposo antes
            // de recuperar el movimiento manual
            if (controlesEnReposo())
            {
                timeoutActivo = false;
                crucetaAnterior = 0;
                ultimoControl = ahora;

                Serial.println("CONTROL RECUPERADO");
            }

            return;
        }

        // Detectar pulsacion del boton Y
bool botonYActual = mando->y();

bool pulsacionHome =
    botonYActual && !botonYAnterior;

botonYAnterior = botonYActual;

if (pulsacionHome && controlesEnReposo())
{
    regresarHome();
    return;
}

procesarCruceta();
    }

    if (!datosRecibidos || !mandoHabilitado)
        return;

    // ==========================================
    // SEGURIDAD ANTE DATOS OBSOLETOS
    // ==========================================

    // ==========================================
// SEGURIDAD ANTE DATOS OBSOLETOS
// ==========================================

uint32_t tiempoSinDatos = ahora - ultimoDato;

if (estadoActual == AUTO_EJECUCION)
{
    if (tiempoSinDatos >= TIMEOUT_AUTOMATICO)
    {
        finalizarModoAutomatico();

        timeoutActivo = true;

        Serial.println(
            "REPRODUCCION CANCELADA POR TIMEOUT"
        );

        return;
    }
}
else if (tiempoSinDatos >= TIMEOUT_MANDO)
{
    if (!timeoutActivo && !controlesEnReposo())
    {
        timeoutActivo = true;

        detenerMovimientos();

        Serial.println("TIMEOUT DEL MANDO");
        Serial.println("MOVIMIENTOS DETENIDOS");
    }
}
    // ==========================================
    // CONTROL PERIODICO CADA 20 MS
    // ==========================================

    if (ahora - ultimoControl < INTERVALO_CONTROL)
        return;

    ultimoControl = ahora;

    // ==========================================
    // MAQUINA DE ESTADOS
    // ==========================================

    switch (estadoActual)
    {
        case MANUAL:

            if (!timeoutActivo)
            {
                controlManual();
            }

            break;

        case AUTO_SELECCION:

            break;

        case AUTO_GRABACION:

            if (estaGrabando())
            {
                if (!timeoutActivo)
                {
                    controlManual();
                }
            }
            else
            {
                detenerMovimientos();

                estadoActual = AUTO_SELECCION;

                Serial.println("GRABACION FINALIZADA");
            }

            break;

        case AUTO_EJECUCION:

            if (!estaReproduciendo())
            {
                detenerMovimientos();

                estadoActual = AUTO_SELECCION;

                Serial.println("REPRODUCCION FINALIZADA");
            }

            break;
    }
}

// ==========================================
// CONSULTAS
// ==========================================

bool joystickConectado()
{
    return mando != nullptr &&
           mando->isConnected();
}

EstadoSistema obtenerEstadoSistema()
{
    return estadoActual;
}
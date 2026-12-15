#include "ServoMG995.h"
#include "esp_err.h"

bool ServoMG995::timerInicializado = false;

ServoMG995::ServoMG995(
    uint8_t pin,
    int anguloMin,
    int anguloMax,
    int anguloInicial,
    int pulsoMin,
    int pulsoMax
)
{
    this->pin = pin;

    // Asignacion independiente de canales LEDC
    switch (pin)
    {
        case 13:
            canal = LEDC_CHANNEL_0;
            break;

        case 14:
            canal = LEDC_CHANNEL_1;
            break;

        case 25:
            canal = LEDC_CHANNEL_2;
            break;

        case 26:
            canal = LEDC_CHANNEL_3;
            break;

        case 32:
            canal = LEDC_CHANNEL_4;
            break;

        case 33:
            canal = LEDC_CHANNEL_5;
            break;

        default:
            canal = LEDC_CHANNEL_MAX;
            break;
    }

    this->anguloMin = constrain(
        anguloMin,
        0,
        RANGO_MAXIMO
    );

    this->anguloMax = constrain(
        anguloMax,
        this->anguloMin,
        RANGO_MAXIMO
    );

    this->pulsoMin = pulsoMin;
    this->pulsoMax = pulsoMax;

    this->anguloActual = constrain(
        anguloInicial,
        this->anguloMin,
        this->anguloMax
    );

    this->pulsoActual = map(
        anguloActual,
        0,
        RANGO_MAXIMO,
        pulsoMin,
        pulsoMax
    );
}

bool ServoMG995::configurarTimer()
{
    if (timerInicializado)
        return true;

    ledc_timer_config_t configuracion = {};

    configuracion.speed_mode = MODO_PWM;
    configuracion.timer_num = TIMER_PWM;
    configuracion.duty_resolution = LEDC_TIMER_16_BIT;
    configuracion.freq_hz = FRECUENCIA_PWM;
    configuracion.clk_cfg = LEDC_AUTO_CLK;

    esp_err_t resultado = ledc_timer_config(&configuracion);

    if (resultado != ESP_OK)
    {
        Serial.printf(
            "ERROR CONFIGURANDO TIMER LEDC: %s\n",
            esp_err_to_name(resultado)
        );

        return false;
    }

    // Inicializar servicio requerido para actualizar PWM
    resultado = ledc_fade_func_install(0);

    if (resultado != ESP_OK)
    {
        Serial.printf(
            "ERROR INICIANDO SERVICIO LEDC: %s\n",
            esp_err_to_name(resultado)
        );

        return false;
    }

    timerInicializado = true;

    Serial.println("TIMER LEDC INICIALIZADO");
    Serial.println("SERVICIO LEDC FADE INICIALIZADO");

    return true;
}

uint32_t ServoMG995::convertirDuty(int pulso)
{
    return static_cast<uint32_t>(
        (
            static_cast<uint64_t>(pulso) *
            (1UL << RESOLUCION_BITS) +
            PERIODO_US / 2
        ) / PERIODO_US
    );
}

void ServoMG995::iniciar()
{
    if (activo)
        return;

    if (canal == LEDC_CHANNEL_MAX)
    {
        Serial.printf(
            "GPIO NO CONFIGURADO: %d\n",
            pin
        );

        return;
    }

    if (!configurarTimer())
        return;

    ledc_channel_config_t configuracion = {};

    configuracion.gpio_num = pin;
    configuracion.speed_mode = MODO_PWM;
    configuracion.channel = canal;
    configuracion.intr_type = LEDC_INTR_DISABLE;
    configuracion.timer_sel = TIMER_PWM;
    configuracion.duty = convertirDuty(pulsoActual);
    configuracion.hpoint = 0;

    esp_err_t resultado = ledc_channel_config(
        &configuracion
    );

    if (resultado != ESP_OK)
    {
        Serial.printf(
            "ERROR GPIO %d: %s\n",
            pin,
            esp_err_to_name(resultado)
        );

        return;
    }

    activo = true;

    Serial.printf(
        "[PWM] GPIO: %d | Canal: %d | "
        "Frecuencia: %lu Hz | Pulso: %d us\n",
        pin,
        static_cast<int>(canal),
        (unsigned long)ledc_get_freq(
            MODO_PWM,
            TIMER_PWM
        ),
        pulsoActual
    );
}

void ServoMG995::detener()
{
    if (!activo)
        return;

    esp_err_t resultado = ledc_stop(
        MODO_PWM,
        canal,
        0
    );

    if (resultado == ESP_OK)
    {
        activo = false;
    }
    else
    {
        Serial.printf(
            "ERROR DETENIENDO GPIO %d: %s\n",
            pin,
            esp_err_to_name(resultado)
        );
    }
}

void ServoMG995::moverGrados(int angulo)
{
    if (!activo)
        return;

    angulo = constrain(
        angulo,
        anguloMin,
        anguloMax
    );

    int pulso = map(
        angulo,
        0,
        RANGO_MAXIMO,
        pulsoMin,
        pulsoMax
    );

    moverPWM(pulso);
}

void ServoMG995::moverPWM(int pulso)
{
    if (!activo)
        return;

    int limiteMin = map(
        anguloMin,
        0,
        RANGO_MAXIMO,
        pulsoMin,
        pulsoMax
    );

    int limiteMax = map(
        anguloMax,
        0,
        RANGO_MAXIMO,
        pulsoMin,
        pulsoMax
    );

    int nuevoPulso = constrain(
        pulso,
        limiteMin,
        limiteMax
    );

    uint32_t duty = convertirDuty(nuevoPulso);

    esp_err_t resultado = ledc_set_duty_and_update(
        MODO_PWM,
        canal,
        duty,
        0
    );

    if (resultado != ESP_OK)
    {
        Serial.printf(
            "ERROR PWM GPIO %d: %s\n",
            pin,
            esp_err_to_name(resultado)
        );

        return;
    }

    pulsoActual = nuevoPulso;

    anguloActual = map(
        pulsoActual,
        pulsoMin,
        pulsoMax,
        0,
        RANGO_MAXIMO
    );
}

void ServoMG995::incrementar(int incremento)
{
    moverGrados(anguloActual + incremento);
}

int ServoMG995::obtenerAngulo()
{
    return anguloActual;
}

int ServoMG995::obtenerPWM()
{
    return pulsoActual;
}

bool ServoMG995::estaActivo()
{
    return activo;
}
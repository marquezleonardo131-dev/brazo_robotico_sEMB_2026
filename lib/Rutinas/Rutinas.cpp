
#include "Rutinas.h"

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/semphr.h"

#include <Preferences.h>
// ==========================================
// CONFIGURACION
// ==========================================

static constexpr uint32_t INTERVALO_GRABACION = 100;
static constexpr uint32_t INTERVALO_TAREA = 20;
static constexpr uint32_t DURACION_MAXIMA = 60000;
static constexpr uint32_t MAX_MOVIMIENTOS = 602;

static constexpr uint32_t TIEMPO_MAX_PREPARACION = 15000;

// ==========================================
// VARIABLES
// ==========================================

static Movimiento rutina[MAX_MOVIMIENTOS];

static uint32_t cantidadMovimientos = 0;

static uint32_t tiempoInicio = 0;
static uint32_t ultimaMuestra = 0;

static uint32_t tiempoReproduccion = 0;
static uint32_t tiempoPreparacion = 0;

static uint32_t indiceReproduccion = 0;

static bool grabando = false;
static bool reproduciendo = false;
static bool preparando = false;

static TaskHandle_t handleRutinas = nullptr;
static SemaphoreHandle_t mutexRutinas = nullptr;

// ==========================================
// CONFIGURACION NVS
// ==========================================

static constexpr char ESPACIO_NVS[] = "brazo";
static constexpr char CLAVE_RUTINA[] = "rutina_v1";

static_assert(
    sizeof(Movimiento) == 16,
    "Tamano inesperado de Movimiento"
);
// ==========================================
// REGISTRAR MOVIMIENTO
// ==========================================

static bool registrarMovimiento()
{
    if (cantidadMovimientos >= MAX_MOVIMIENTOS)
        return false;

    Movimiento movimiento;

    movimiento.tiempo = millis() - tiempoInicio;

    if (!obtenerPosicionesPWM(movimiento.pwm))
        return false;

    rutina[cantidadMovimientos] = movimiento;

    cantidadMovimientos++;

    return true;
}

// ==========================================
// ENVIAR POSTURA A LOS SEIS SERVOS
// ==========================================

static bool enviarPostura(const Movimiento& movimiento)
{
    bool resultado = true;

    for (int i = 0; i < TOTAL_SERVOS; i++)
    {
        if (!enviarPWM(
            static_cast<Articulacion>(i),
            movimiento.pwm[i]
        ))
        {
            resultado = false;
        }
    }

    return resultado;
}

// ==========================================
// COMPROBAR POSTURA SOLICITADA
// ==========================================

static bool posturaAlcanzada(
    const Movimiento& movimiento
)
{
    uint16_t actuales[TOTAL_SERVOS];

    if (!obtenerPosicionesPWM(actuales))
        return false;

    for (int i = 0; i < TOTAL_SERVOS; i++)
    {
        if (actuales[i] != movimiento.pwm[i])
            return false;
    }

    return true;
}

// ==========================================
// SOLICITAR MANTENER POSICION ACTUAL
// ==========================================

static void mantenerPosicion()
{
    uint16_t actuales[TOTAL_SERVOS];

    if (!obtenerPosicionesPWM(actuales))
        return;

    for (int i = 0; i < TOTAL_SERVOS; i++)
    {
        enviarPWM(
            static_cast<Articulacion>(i),
            actuales[i]
        );
    }
}

// ==========================================
// PROCESAR GRABACION
// ==========================================

static void procesarGrabacion()
{
    uint32_t ahora = millis();

    if (ahora - ultimaMuestra < INTERVALO_GRABACION)
        return;

    ultimaMuestra = ahora;

    if (!registrarMovimiento() ||
        ahora - tiempoInicio >= DURACION_MAXIMA ||
        cantidadMovimientos >= MAX_MOVIMIENTOS)
    {
        grabando = false;

        Serial.println("GRABACION FINALIZADA");

        Serial.printf(
            "Registros: %lu\n",
            static_cast<unsigned long>(
                cantidadMovimientos
            )
        );
    }
}

// ==========================================
// PROCESAR REPRODUCCION
// ==========================================

static void procesarReproduccion()
{
    // Primero regresar a la postura inicial
    if (preparando)
    {
        if (posturaAlcanzada(rutina[0]))
        {
            preparando = false;

            tiempoReproduccion = millis();

            indiceReproduccion = 1;

            Serial.println("POSTURA INICIAL ALCANZADA");
            Serial.println("REPRODUCCION INICIADA");
        }
        else if (
            millis() - tiempoPreparacion >=
            TIEMPO_MAX_PREPARACION
        )
        {
            mantenerPosicion();

            preparando = false;
            reproduciendo = false;

            Serial.println(
                "ERROR: POSTURA INICIAL NO ALCANZADA"
            );
        }

        return;
    }

    uint32_t transcurrido =
        millis() - tiempoReproduccion;

    // Buscar la ultima muestra correspondiente
    // al tiempo actual de reproduccion

    uint32_t siguiente = indiceReproduccion;

    while (
        siguiente < cantidadMovimientos &&
        transcurrido >= rutina[siguiente].tiempo
    )
    {
        siguiente++;
    }

    if (siguiente > indiceReproduccion)
    {
        uint32_t indice = siguiente - 1;

        if (!enviarPostura(rutina[indice]))
        {
            mantenerPosicion();

            reproduciendo = false;

            Serial.println(
                "ERROR ENVIANDO POSTURA"
            );

            return;
        }

        indiceReproduccion = siguiente;

        Serial.printf(
            "REPRODUCIENDO | %lu / %lu | %lu ms\n",
            static_cast<unsigned long>(
                indiceReproduccion
            ),
            static_cast<unsigned long>(
                cantidadMovimientos
            ),
            static_cast<unsigned long>(
                transcurrido
            )
        );
    }

    // Esperar a que termine el ultimo movimiento
    if (indiceReproduccion >= cantidadMovimientos)
    {
        const Movimiento& ultimo =
            rutina[cantidadMovimientos - 1];

        if (posturaAlcanzada(ultimo))
        {
            reproduciendo = false;

            Serial.println("========================");
            Serial.println("REPRODUCCION FINALIZADA");
            Serial.println("MANTENIENDO POSICION");
            Serial.println("========================");
        }
        else if (
            transcurrido >
            ultimo.tiempo + TIEMPO_MAX_PREPARACION
        )
        {
            mantenerPosicion();

            reproduciendo = false;

            Serial.println(
                "ERROR: POSTURA FINAL NO ALCANZADA"
            );
        }
    }
}

// ==========================================
// TAREA FREERTOS DE RUTINAS
// ==========================================

static void tareaRutinas(void* parametro)
{
    TickType_t tiempoAnterior = xTaskGetTickCount();

    
for (;;)
{
    vTaskDelayUntil(
        &tiempoAnterior,
        pdMS_TO_TICKS(INTERVALO_TAREA)
    );

    bool guardarAutomaticamente = false;

    xSemaphoreTake(
        mutexRutinas,
        portMAX_DELAY
    );

    if (grabando)
    {
        procesarGrabacion();

        if (!grabando)
        {
            guardarAutomaticamente = true;
        }
    }
    else if (reproduciendo)
    {
        procesarReproduccion();
    }

    xSemaphoreGive(mutexRutinas);

    if (guardarAutomaticamente)
    {
        guardarRutinaNVS();
    }
}

}

// ==========================================
// INICIALIZAR MODULO
// ==========================================

bool iniciarRutinas()
{
    if (handleRutinas != nullptr)
        return true;

    mutexRutinas = xSemaphoreCreateMutex();

    if (mutexRutinas == nullptr)
        return false;

    BaseType_t resultado = xTaskCreate(
        tareaRutinas,
        "RUTINAS",
        4096,
        nullptr,
        1,
        &handleRutinas
    );

    if (resultado != pdPASS)
    {
        vSemaphoreDelete(mutexRutinas);

        mutexRutinas = nullptr;
        handleRutinas = nullptr;

        return false;
    }

    Serial.println("MODULO DE RUTINAS INICIADO");

    return true;
}

// ==========================================
// INICIAR GRABACION
// ==========================================

bool iniciarGrabacion()
{
    if (mutexRutinas == nullptr)
        return false;

    xSemaphoreTake(mutexRutinas, portMAX_DELAY);

    if (grabando || reproduciendo)
    {
        xSemaphoreGive(mutexRutinas);
        return false;
    }

    cantidadMovimientos = 0;

    tiempoInicio = millis();
    ultimaMuestra = tiempoInicio;

    grabando = registrarMovimiento();

    bool resultado = grabando;

    xSemaphoreGive(mutexRutinas);

    if (resultado)
    {
        Serial.println("========================");
        Serial.println("GRABACION INICIADA");
        Serial.println("Presiona R para finalizar");
        Serial.println("========================");
    }

    return resultado;
}

// ==========================================
// DETENER GRABACION
// ==========================================

bool detenerGrabacion()
{
    if (mutexRutinas == nullptr)
        return false;

    xSemaphoreTake(mutexRutinas, portMAX_DELAY);

    if (!grabando)
    {
        xSemaphoreGive(mutexRutinas);
        return false;
    }

    registrarMovimiento();

    grabando = false;

    uint32_t total = cantidadMovimientos;

    uint32_t duracion =
        rutina[total - 1].tiempo;

    xSemaphoreGive(mutexRutinas);

    Serial.println("========================");
    Serial.println("GRABACION FINALIZADA");

    Serial.printf(
        "Registros: %lu\n",
        static_cast<unsigned long>(total)
    );

    Serial.printf(
        "Duracion: %.2f segundos\n",
        duracion / 1000.0
    );

    Serial.printf(
        "Memoria: %u bytes\n",
        static_cast<unsigned>(
            total * sizeof(Movimiento)
        )
    );

    Serial.println("Rutina almacenada en RAM");
    Serial.println("========================");

    if (!guardarRutinaNVS())
    {
    Serial.println(
        "AVISO: Rutina conservada solamente en RAM"
    );
    }

return true;

    return true;
}

// ==========================================
// INICIAR REPRODUCCION
// ==========================================

bool reproducirRutina()
{
    if (mutexRutinas == nullptr)
        return false;

    xSemaphoreTake(mutexRutinas, portMAX_DELAY);

    if (grabando ||
        reproduciendo ||
        cantidadMovimientos < 2)
    {
        xSemaphoreGive(mutexRutinas);

        Serial.println(
            "NO SE PUEDE REPRODUCIR LA RUTINA"
        );

        return false;
    }

    reproduciendo = true;
    preparando = true;

    indiceReproduccion = 0;

    tiempoPreparacion = millis();

    bool resultado = enviarPostura(rutina[0]);

    if (!resultado)
    {
        mantenerPosicion();

        reproduciendo = false;
        preparando = false;
    }

    xSemaphoreGive(mutexRutinas);

    if (resultado)
    {
        Serial.println("========================");
        Serial.println("PREPARANDO REPRODUCCION");
        Serial.println("Regresando a postura inicial");
        Serial.println("Presiona X para cancelar");
        Serial.println("========================");
    }

    return resultado;
}

// ==========================================
// CANCELAR REPRODUCCION
// ==========================================

bool cancelarReproduccion()
{
    if (mutexRutinas == nullptr)
        return false;

    xSemaphoreTake(mutexRutinas, portMAX_DELAY);

    if (!reproduciendo)
    {
        xSemaphoreGive(mutexRutinas);
        return false;
    }

    reproduciendo = false;
    preparando = false;

    mantenerPosicion();

    xSemaphoreGive(mutexRutinas);

    Serial.println("REPRODUCCION CANCELADA");

    return true;
}

// ==========================================
// CONSULTAR ESTADOS
// ==========================================

bool estaGrabando()
{
    if (mutexRutinas == nullptr)
        return false;

    xSemaphoreTake(mutexRutinas, portMAX_DELAY);

    bool estado = grabando;

    xSemaphoreGive(mutexRutinas);

    return estado;
}

bool estaReproduciendo()
{
    if (mutexRutinas == nullptr)
        return false;

    xSemaphoreTake(mutexRutinas, portMAX_DELAY);

    bool estado = reproduciendo;

    xSemaphoreGive(mutexRutinas);

    return estado;
}

// ==========================================
// MOSTRAR RUTINA
// ==========================================

void mostrarRutina()
{
    if (mutexRutinas == nullptr)
        return;

    xSemaphoreTake(mutexRutinas, portMAX_DELAY);

    if (grabando || reproduciendo)
    {
        xSemaphoreGive(mutexRutinas);

        Serial.println("MODULO OCUPADO");

        return;
    }

    if (cantidadMovimientos == 0)
    {
        xSemaphoreGive(mutexRutinas);

        Serial.println("NO HAY RUTINA GRABADA");

        return;
    }

    Serial.println("RUTINA REGISTRADA");

    Serial.println(
        "Tiempo(ms),Base,Hombro,Codo,Muneca,Giro,Pinza"
    );

    for (uint32_t i = 0; i < cantidadMovimientos; i++)
    {
        Serial.printf(
            "%lu,%u,%u,%u,%u,%u,%u\n",
            static_cast<unsigned long>(
                rutina[i].tiempo
            ),
            static_cast<unsigned>(rutina[i].pwm[0]),
            static_cast<unsigned>(rutina[i].pwm[1]),
            static_cast<unsigned>(rutina[i].pwm[2]),
            static_cast<unsigned>(rutina[i].pwm[3]),
            static_cast<unsigned>(rutina[i].pwm[4]),
            static_cast<unsigned>(rutina[i].pwm[5])
        );

        vTaskDelay(pdMS_TO_TICKS(10));
    }

    xSemaphoreGive(mutexRutinas);

    Serial.println("FIN DE LA RUTINA");
}

// ==========================================
// GUARDAR RUTINA EN NVS
// ==========================================

bool guardarRutinaNVS()
{
    if (mutexRutinas == nullptr)
        return false;

    xSemaphoreTake(mutexRutinas, portMAX_DELAY);

    if (grabando ||
        reproduciendo ||
        cantidadMovimientos < 2)
    {
        xSemaphoreGive(mutexRutinas);
        return false;
    }

    Preferences preferencias;

    if (!preferencias.begin(ESPACIO_NVS, false))
    {
        xSemaphoreGive(mutexRutinas);

        Serial.println("ERROR ABRIENDO NVS");

        return false;
    }

    size_t bytes =
        cantidadMovimientos * sizeof(Movimiento);

    size_t escritos = preferencias.putBytes(
        CLAVE_RUTINA,
        rutina,
        bytes
    );

    preferencias.end();

    xSemaphoreGive(mutexRutinas);

    if (escritos != bytes)
    {
        Serial.println("ERROR GUARDANDO RUTINA EN NVS");

        return false;
    }

    Serial.println("========================");
    Serial.println("RUTINA GUARDADA EN NVS");

    Serial.printf(
        "Bytes almacenados: %u\n",
        static_cast<unsigned>(escritos)
    );

    Serial.println("========================");

    return true;
}

// ==========================================
// RECUPERAR RUTINA DESDE NVS
// ==========================================

bool cargarRutinaNVS()
{
    if (mutexRutinas == nullptr)
        return false;

    xSemaphoreTake(mutexRutinas, portMAX_DELAY);

    if (grabando || reproduciendo)
    {
        xSemaphoreGive(mutexRutinas);
        return false;
    }

    Preferences preferencias;

    if (!preferencias.begin(ESPACIO_NVS, true))
    {
        xSemaphoreGive(mutexRutinas);

        Serial.println("NO HAY RUTINA GUARDADA");

        return false;
    }

    size_t bytes = preferencias.getBytesLength(
        CLAVE_RUTINA
    );

    if (bytes < 2 * sizeof(Movimiento) ||
        bytes > sizeof(rutina) ||
        bytes % sizeof(Movimiento) != 0)
    {
        preferencias.end();

        xSemaphoreGive(mutexRutinas);

        Serial.println("RUTINA INEXISTENTE O INVALIDA");

        return false;
    }

    size_t leidos = preferencias.getBytes(
        CLAVE_RUTINA,
        rutina,
        bytes
    );

    preferencias.end();

    if (leidos != bytes)
    {
        cantidadMovimientos = 0;

        xSemaphoreGive(mutexRutinas);

        Serial.println("ERROR RECUPERANDO RUTINA");

        return false;
    }

    uint32_t total = bytes / sizeof(Movimiento);

    // Validar los datos recuperados
    bool valida = true;

    for (uint32_t i = 0; i < total; i++)
    {
        if (i > 0 &&
            rutina[i].tiempo < rutina[i - 1].tiempo)
        {
            valida = false;
        }

        if (rutina[i].tiempo > DURACION_MAXIMA + 1000)
        {
            valida = false;
        }

        for (int j = 0; j < TOTAL_SERVOS; j++)
        {
            int pwmMaximo = (j == PINZA) ? 1591 : 2050;

            if (rutina[i].pwm[j] < 950 ||
                rutina[i].pwm[j] > pwmMaximo)
            {
                valida = false;
            }
        }
    }

    if (!valida)
    {
        cantidadMovimientos = 0;

        xSemaphoreGive(mutexRutinas);

        Serial.println("DATOS DE RUTINA INVALIDOS");

        return false;
    }

    cantidadMovimientos = total;

    uint32_t duracion =
        rutina[total - 1].tiempo;

    xSemaphoreGive(mutexRutinas);

    Serial.println("========================");
    Serial.println("RUTINA RECUPERADA DESDE NVS");

    Serial.printf(
        "Registros: %lu\n",
        static_cast<unsigned long>(total)
    );

    Serial.printf(
        "Duracion: %.2f segundos\n",
        duracion / 1000.0
    );

    Serial.println("Presiona P para reproducir");
    Serial.println("========================");

    return true;
}

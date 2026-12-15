
#include <Bluepad32.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <freertos/queue.h>
#include <freertos/semphr.h>

// ==================================================
// 1. CONSTANTES
// ==================================================

const uint16_t MASK_A  = 0x0001;
const uint16_t MASK_B  = 0x0002;
const uint16_t MASK_X  = 0x0004;
const uint16_t MASK_Y  = 0x0008;
const uint16_t MASK_LB = 0x0010;
const uint16_t MASK_RB = 0x0020;

const uint8_t ARRIBA    = 0x01;
const uint8_t ABAJO     = 0x02;
const uint8_t DERECHA   = 0x04;
const uint8_t IZQUIERDA = 0x08;

const int ZONA_MUERTA = 100;
const int ZONA_GATILLO = 50;
const int NUM_SERVOS = 6;

const uint32_t TIMEOUT_MANDO = 500;

const TickType_t PERIODO_BT = pdMS_TO_TICKS(10);
const TickType_t PERIODO_CONTROL = pdMS_TO_TICKS(20);
const TickType_t PERIODO_SERIAL = pdMS_TO_TICKS(250);


// ==================================================
// 2. ESTRUCTURAS Y ESTADOS
// ==================================================

enum EstadoSistema{ MANUAL, AUTO_SELECCION, AUTO_GRABACION, AUTO_EJECUCION };

struct DatosMando {
    bool conectado;
    bool errorEventos;

    uint32_t sesion;
    uint32_t ultimoReporte;

    uint16_t botones;
    uint8_t cruceta;

    int LX, LY, RX, RY;
    int LT, RT;
};

// Flancos de subida de los botones y cruceta.
struct EventoMando {
    uint32_t sesion;
    uint16_t botones;
    uint8_t cruceta;
};

struct EstadoControl{
    EstadoSistema modo;

    bool conectado;
    bool habilitado;
    bool orientacion;
    bool precision;

    float velocidad[NUM_SERVOS];
};


// ==================================================
// 3. RECURSOS FREERTOS
// ==================================================

QueueHandle_t colaMando;
QueueHandle_t colaEventos;
QueueHandle_t colaEstado;
SemaphoreHandle_t mutexSerial;

// Prototipos para los tipos personalizados.
void controlManual(const DatosMando& datos, EstadoControl& salida);

// Escritura serial protegida.
void mensaje(const char* texto)
{
    if (xSemaphoreTake(mutexSerial, 0) == pdTRUE)
    {
        Serial.println(texto);
        xSemaphoreGive(mutexSerial);
    }
}

// ==================================================
// 4. TASK BLUETOOTH
// ==================================================

// Variables utilizadas exclusivamente por Bluetooth.
ControllerPtr mando = nullptr;

uint32_t sesion = 0;
bool errorEventos = false;

void mandoConectado(ControllerPtr ctl){
    if (mando == nullptr && ctl->isGamepad()) continue;
        mando = ctl;
        sesion++;
        errorEventos = false;
}

void mandoDesconectado(ControllerPtr ctl){
    if (ctl == mando) continue;
        mando = nullptr;
        sesion++;
        errorEventos = false;
}

void TaskBluetooth(void* parametros){
    BP32.setup(&mandoConectado, &mandoDesconectado);
    BP32.enableVirtualDevice(false);

    DatosMando datos = {};

    uint16_t botonesAnteriores = 0;
    uint8_t crucetaAnterior = 0;

    uint32_t sesionAnterior = 0;
    bool eventosHabilitados = false;

    for (;;){
        
        bool nuevosDatos = BP32.update();

        // Reiniciar los datos al cambiar de conexion.
        if (sesion != sesionAnterior){
            datos = {};
            sesionAnterior = sesion;
            eventosHabilitados = false;

            botonesAnteriores = 0;
            crucetaAnterior = 0;
        }

        datos.sesion = sesion;

        if (mando && mando->isConnected() && mando->hasData() && nuevosDatos){
            // Lectura del mando.
            datos.conectado = true;
            datos.ultimoReporte = millis();

            datos.botones = mando->buttons();
            datos.cruceta = mando->dpad();

            datos.LX = mando->axisX();
            datos.LY = mando->axisY();
            datos.RX = mando->axisRX();
            datos.RY = mando->axisRY();

            datos.LT = mando->brake();
            datos.RT = mando->throttle();

            // Detectar flancos de subida.
            EventoMando evento = {};

            evento.sesion = sesion;
            evento.botones = datos.botones & ~botonesAnteriores;
            evento.cruceta = datos.cruceta & ~crucetaAnterior;

            botonesAnteriores = datos.botones;
            crucetaAnterior   = datos.cruceta;

            // Esperar que los botones sean liberados.
            if (!eventosHabilitados){
                eventosHabilitados = datos.botones == 0 && datos.cruceta == 0;

            } else if (!errorEventos && (evento.botones || evento.cruceta)){
                if (xQueueSend(colaEventos, &evento, 0) != pdTRUE) errorEventos = true;
            }
        }

        // Invalidar datos antiguos o desconectados.
        if (!mando || !mando->isConnected() || millis() - datos.ultimoReporte >= TIMEOUT_MANDO) {
            datos.conectado = false;
            eventosHabilitados = false;
        }

        datos.errorEventos = errorEventos;

        xQueueOverwrite(colaMando, &datos);

        vTaskDelay(PERIODO_BT);
    }
}


// ==================================================
// 5. TASK CONTROL
// ==================================================

// Convertir un joystick a velocidad de -100 a +100%.
float calcularVelocidad(int eje, float factor){
    if (abs(eje) <= ZONA_MUERTA) return 0;

    int limite = eje < 0 ? 512 : 511;

    float velocidad = (abs(eje) - ZONA_MUERTA)
                      * 100.0f / (limite - ZONA_MUERTA);

    velocidad = constrain(velocidad, 0.0f, 100.0f);

    return eje < 0 ? -velocidad * factor
                   :  velocidad * factor;
}

// Control hibrido de las seis articulaciones.
void controlManual(const DatosMando& datos, EstadoControl& salida){
    salida.orientacion = datos.botones & MASK_LB;
    salida.precision = datos.botones & MASK_RB;

    float factor = salida.precision ? 0.25f : 1.0f;

    if (salida.orientacion){
        salida.velocidad[3] = calcularVelocidad(datos.LY, factor);
        salida.velocidad[4] = calcularVelocidad(datos.RX, factor);
    }
    else{
        salida.velocidad[0] = calcularVelocidad(datos.LX, factor);
        salida.velocidad[1] = calcularVelocidad(datos.LY, factor);
        salida.velocidad[2] = calcularVelocidad(datos.RY, factor);
    }

    // Control independiente de la pinza.
    bool abrir  = datos.LT > ZONA_GATILLO;
    bool cerrar = datos.RT > ZONA_GATILLO;

    if (abrir != cerrar){
        int intensidad = abrir ? datos.LT : datos.RT;

        float velocidad = (intensidad - ZONA_GATILLO)
                          * 100.0f / (1023 - ZONA_GATILLO);

        velocidad = constrain(velocidad, 0.0f, 100.0f);

        salida.velocidad[5] = abrir ? velocidad * factor
                                    : -velocidad * factor;
    }
}

void TaskControl(void* parametros) {
    EstadoSistema modo = MANUAL;

    uint32_t sesionAnterior = 0;
    bool habilitado = false;

    for (;;) {
        DatosMando datos = {};
        EstadoControl salida = {};
        EventoMando evento;

        xQueuePeek(colaMando, &datos, 0);

        // Seguridad ante una nueva conexion.
        if (datos.sesion != sesionAnterior){
            sesionAnterior = datos.sesion;
            modo = MANUAL;
            habilitado = false;
        }

        bool comunicacionValida =
            datos.conectado && !datos.errorEventos &&
            millis() - datos.ultimoReporte < TIMEOUT_MANDO;

        if (!comunicacionValida){
            modo = MANUAL;
            habilitado = false;

            xQueueReset(colaEventos);
        } else {
            // Habilitar solamente con controles neutrales.
            if (!habilitado){
                habilitado =
                    abs(datos.LX) <= ZONA_MUERTA &&
                    abs(datos.LY) <= ZONA_MUERTA &&
                    abs(datos.RX) <= ZONA_MUERTA &&
                    abs(datos.RY) <= ZONA_MUERTA &&
                    datos.LT <= ZONA_GATILLO &&
                    datos.RT <= ZONA_GATILLO;
            }

            // Regreso prioritario al modo manual.
            if (datos.cruceta & ABAJO) {
                if (modo != MANUAL)
                    habilitado = false;

                modo = MANUAL;
                xQueueReset(colaEventos);
            } else {
                // Procesar hasta cuatro eventos por ciclo.
                for (int i = 0; i < 4; i++){
                    if (xQueueReceive(colaEventos, &evento, 0) != pdTRUE) break;
                    if (evento.sesion != datos.sesion) continue;

                    EstadoSistema modoAnterior = modo;

                    // Navegacion entre estados.
                    if (evento.cruceta & ABAJO) modo = MANUAL;

                    else if (evento.cruceta == ARRIBA) modo = AUTO_SELECCION;

                    else if (modo == AUTO_SELECCION)
                    {
                        if (evento.cruceta == IZQUIERDA)
                            modo = AUTO_GRABACION;
                        
                        else if (evento.cruceta == DERECHA)
                            modo = AUTO_EJECUCION;
                    }

                    // Eventos de grabacion.
                    if (modo == AUTO_GRABACION)
                    {
                        if (evento.botones & MASK_A)
                            mensaje("EVENTO: CAPTURAR PUNTO");

                        if (evento.botones & MASK_B)
                            mensaje("EVENTO: ELIMINAR PUNTO");

                        if (evento.botones & MASK_X)
                            mensaje("EVENTO: GUARDAR RUTINA");

                        if (evento.botones & MASK_Y)
                            mensaje("EVENTO: CONFIGURAR TIEMPOS");
                    }

                    // Eventos de ejecucion.
                    else if (modo == AUTO_EJECUCION) {

                        if (evento.botones & MASK_B) {
                            mensaje("EVENTO: CANCELAR RUTINA");
                            modo = AUTO_SELECCION;
                        } else if (evento.botones & MASK_A) mensaje("EVENTO: INICIAR RUTINA");
                    }

                    if (modo != modoAnterior)  habilitado = false;
                }
            }

            // MAQUINA DE ESTADOS PRINCIPAL.
            if (habilitado)
            {
                switch (modo)
                {
                    case MANUAL:
                        controlManual(datos, salida);
                        break;

                    case AUTO_SELECCION:
                        // Esperar seleccion del usuario.
                        break;

                    case AUTO_GRABACION:
                        controlManual(datos, salida);
                        // Pendiente: captura de posiciones.
                        break;

                    case AUTO_EJECUCION:
                        // Pendiente: reproducir rutina.
                        break;
                }
            }
        }

        salida.modo = modo;
        salida.conectado = comunicacionValida;
        salida.habilitado = habilitado;

        xQueueOverwrite(colaEstado, &salida);

        vTaskDelay(PERIODO_CONTROL);
    }
}


// ==================================================
// 6. TASK SERIAL
// ==================================================

void TaskSerial(void* parametros) {
    const char* modos[] = {
        "MANUAL",
        "AUTO_SELECCION",
        "AUTO_GRABACION",
        "AUTO_EJECUCION"
    };

    const char* servos[] = {
        "BASE",
        "HOMBRO",
        "CODO",
        "INCLINACION",
        "ROTACION",
        "PINZA"
    };

    for (;;)
    {
        EstadoControl datos = {};

        if (xQueuePeek(colaEstado, &datos, 0) == pdTRUE)
        {
            if (xSemaphoreTake(mutexSerial, pdMS_TO_TICKS(10)) == pdTRUE)
            {
                Serial.println("==============================");

                Serial.printf("Modo: %s\n", modos[datos.modo]);

                Serial.printf("Mando: %s\n",
                    datos.conectado ? "ACTIVO" : "SIN DATOS");

                Serial.printf("Control: %s\n",
                    datos.habilitado ? "HABILITADO" : "BLOQUEADO");

                Serial.printf("LB: %d | RB: %d\n",
                    datos.orientacion, datos.precision);

                for (int i = 0; i < NUM_SERVOS; i++)
                {
                    Serial.printf("S%d %-12s | %+.1f%%\n",
                        i + 1, servos[i], datos.velocidad[i]);
                }

                xSemaphoreGive(mutexSerial);
            }
        }

        vTaskDelay(PERIODO_SERIAL);
    }
}


// ==================================================
// 7. SETUP
// ==================================================

void setup()
{
    Serial.begin(115200);

    // Verificar periodos validos.
    if (!PERIODO_BT || !PERIODO_CONTROL || !PERIODO_SERIAL) {
        Serial.println("ERROR: Periodos RTOS invalidos");
        return;
    }

    // Crear recursos de comunicacion.
    colaMando = xQueueCreate(1, sizeof(DatosMando));
    colaEventos = xQueueCreate(16, sizeof(EventoMando));
    colaEstado = xQueueCreate(1, sizeof(EstadoControl));

    mutexSerial = xSemaphoreCreateMutex();

    if (!colaMando || !colaEventos || !colaEstado || !mutexSerial) {
        Serial.println("ERROR: Recursos insuficientes");
        return;
    }

    // Crear tareas: funcion, nombre, pila, parametros,
    // prioridad, identificador y nucleo.
    BaseType_t serial = xTaskCreatePinnedToCore(
        TaskSerial, "Serial", 4096, nullptr, 1, nullptr, 1);

    BaseType_t control = xTaskCreatePinnedToCore(
        TaskControl, "Control", 4096, nullptr, 2, nullptr, 1);

    if (serial != pdPASS || control != pdPASS)
    {
        mensaje("ERROR: No se crearon todas las tareas");
        return;
    }

    BaseType_t bluetooth = xTaskCreatePinnedToCore(
        TaskBluetooth, "Bluetooth", 8192, nullptr, 2, nullptr, 1);

    if (bluetooth != pdPASS)
    {
        mensaje("ERROR: No se creo Bluetooth");
        return;
    }

    mensaje("BRAZO ROBOTICO - FREERTOS");
}


// ==================================================
// 8. LOOP
// ==================================================

void loop()
{
    vTaskDelay(pdMS_TO_TICKS(1000));
}
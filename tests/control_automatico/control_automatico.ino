
#include <Bluepad32.h>

// ==================================================
// 1. VARIABLES GLOBALES Y CONSTANTES
// ==================================================

// Referencia al mando Xbox conectado.
ControllerPtr mando = nullptr;

// Mascaras de los botones superiores.
const uint16_t MASK_LB = 0x0010;
const uint16_t MASK_RB = 0x0020;

// Mascaras de la cruceta de Bluepad32.
const uint8_t DPAD_ARRIBA    = 0x01;
const uint8_t DPAD_ABAJO     = 0x02;
const uint8_t DPAD_DERECHA   = 0x04;
const uint8_t DPAD_IZQUIERDA = 0x08;

// Zonas muertas de joysticks y gatillos.
const int ZONA_MUERTA = 100;
const int ZONA_MUERTA_GATILLO = 50;

// Banderas del control hibrido.
bool modoOrientacion = false;
bool modoPrecision = false;

float factorVelocidad = 1.0f;

// Almacena el estado anterior de la cruceta.
uint8_t crucetaAnterior = 0;

// Permite esperar que se libere la cruceta
// despues de conectar el mando.
bool crucetaHabilitada = false;


// ==================================================
// 2. MAQUINA DE ESTADOS FINITOS (FSM)
// ==================================================

// Enumeracion de todos los estados posibles.
enum EstadoSistema
{
    MANUAL,
    AUTO_SELECCION,
    AUTO_GRABACION,
    AUTO_EJECUCION
};

// Estado inicial del sistema.
EstadoSistema estadoActual = MANUAL;


// ==================================================
// 3. CAMBIO DE ESTADO
// ==================================================

// Esta funcion centraliza las transiciones
// entre los diferentes estados del sistema.
void cambiarEstado(EstadoSistema nuevoEstado)
{
    // Si ya estamos en ese estado,
    // no necesitamos realizar otra transicion.
    if (estadoActual == nuevoEstado)
    {
        return;
    }

    // Advertencia de parada simulada.
    Serial.println("DETENER MOVIMIENTOS");

    // Actualizar el estado del sistema.
    estadoActual = nuevoEstado;

    Serial.println("==============================");
    Serial.println("CAMBIO DE ESTADO");

    // Mostrar el nuevo estado seleccionado.
    switch (estadoActual)
    {
        case MANUAL:
            Serial.println("MODO MANUAL");
            break;

        case AUTO_SELECCION:
            Serial.println("MODO AUTOMATICO");
            Serial.println("IZQUIERDA: GRABACION");
            Serial.println("DERECHA: EJECUCION");
            break;

        case AUTO_GRABACION:
            Serial.println("MODO GRABACION");
            Serial.println("Control hibrido habilitado");
            break;

        case AUTO_EJECUCION:
            Serial.println("MODO EJECUCION");
            Serial.println("Control manual deshabilitado");
            Serial.println("Esperando rutina");
            break;
    }

    Serial.println("==============================");
}


// ==================================================
// 4. CONEXION BLUETOOTH
// ==================================================

void mandoConectado(ControllerPtr ctl)
{
    // Aceptar solamente un mando de tipo gamepad.
    if (mando != nullptr || !ctl->isGamepad())
    {
        return;
    }

    mando = ctl;

    // Reiniciar las variables de navegacion.
    crucetaAnterior = 0;
    crucetaHabilitada = false;

    Serial.println("MANDO CONECTADO");

    Serial.printf("Modelo: %s\n",
                  ctl->getModelName().c_str());

    Serial.println("MODO MANUAL");
}


// Funcion ejecutada al desconectar el mando.
void mandoDesconectado(ControllerPtr ctl)
{
    // Ignorar desconexiones de otros dispositivos.
    if (ctl != mando)
    {
        return;
    }

    mando = nullptr;

    // Restablecer las banderas.
    modoOrientacion = false;
    modoPrecision = false;
    factorVelocidad = 1.0f;

    // Restablecer la navegacion.
    crucetaAnterior = 0;
    crucetaHabilitada = false;

    // Cancelar cualquier modo automatico.
    estadoActual = MANUAL;

    Serial.println("MANDO DESCONECTADO");
    Serial.println("DETENER TODOS LOS MOVIMIENTOS");
}


// ==================================================
// 5. LECTURA DE LA CRUCETA
// ==================================================

void procesarCruceta()
{
    // Leer el estado actual de la cruceta.
    uint8_t cruceta = mando->dpad();

    // Despues de conectar el mando, esperar
    // a que la cruceta este completamente liberada.
    if (!crucetaHabilitada)
    {
        crucetaAnterior = cruceta;

        if (cruceta == 0)
        {
            crucetaHabilitada = true;
        }

        return;
    }

    // Detectar los bits que cambiaron de 0 a 1.
    // Esto se conoce como flanco de subida.
    uint8_t pulsados = cruceta & ~crucetaAnterior;

    // Guardar el estado para la siguiente lectura.
    crucetaAnterior = cruceta;

    // Si no existe una nueva pulsacion,
    // no realizamos ningun cambio de estado.
    if (pulsados == 0)
    {
        return;
    }

    // Mostrar el valor hexadecimal para verificar
    // experimentalmente las mascaras de la cruceta.
    Serial.printf("Cruceta: 0x%02X\n", cruceta);

    // ABAJO tiene prioridad.
    // Permite regresar al modo manual
    // desde cualquier estado.
    if (pulsados & DPAD_ABAJO)
    {
        cambiarEstado(MANUAL);
        return;
    }

    // ARRIBA permite entrar al menu automatico.
    if (cruceta == DPAD_ARRIBA)
    {
        cambiarEstado(AUTO_SELECCION);
        return;
    }

    // Izquierda y derecha solamente funcionan
    // cuando estamos en el menu automatico.
    if (estadoActual == AUTO_SELECCION)
    {
        if (cruceta == DPAD_IZQUIERDA)
        {
            cambiarEstado(AUTO_GRABACION);
        }
        else if (cruceta == DPAD_DERECHA)
        {
            cambiarEstado(AUTO_EJECUCION);
        }
    }
}


// ==================================================
// 6. ZONA MUERTA
// ==================================================

int zonaMuerta(int valor)
{
    // Eliminar desplazamientos pequenos
    // cercanos al centro del joystick.
    if (abs(valor) <= ZONA_MUERTA)
    {
        return 0;
    }

    return valor;
}


// ==================================================
// 7. SIMULACION DE LOS SERVOMOTORES
// ==================================================

void moverServo(const char* nombre, int valor)
{
    // Aplicar la zona muerta.
    valor = zonaMuerta(valor);

    // Si el joystick esta en reposo,
    // no solicitamos movimiento.
    if (valor == 0)
    {
        return;
    }

    // Limite del joystick segun su direccion.
    int limite = (valor < 0) ? 512 : 511;

    // Convertir el desplazamiento en porcentaje.
    float velocidad =
        (abs(valor) - ZONA_MUERTA)
        * 100.0f
        / (limite - ZONA_MUERTA);

    velocidad = constrain(velocidad, 0.0f, 100.0f);

    // Aplicar el factor de precision.
    velocidad = velocidad * factorVelocidad;

    Serial.print(nombre);

    // Determinar la direccion solicitada.
    if (valor > 0)
    {
        Serial.print(" | POSITIVO");
    }
    else
    {
        Serial.print(" | NEGATIVO");
    }

    Serial.printf(" | Velocidad: %.1f%%\n",
                  velocidad);
}


// ==================================================
// 8. CONTROL INDEPENDIENTE DE LA PINZA
// ==================================================

void controlarPinza(int LT, int RT)
{
    // LT abre la pinza.
    // RT cierra la pinza.
    bool abrir = LT > ZONA_MUERTA_GATILLO;
    bool cerrar = RT > ZONA_MUERTA_GATILLO;

    // Evitar instrucciones contradictorias.
    if (abrir && cerrar)
    {
        Serial.println("S6 PINZA | DETENIDA");
        Serial.println("LT Y RT PRESIONADOS");
        return;
    }

    int intensidad = 0;

    if (abrir)
    {
        intensidad = LT;
        Serial.print("S6 PINZA | ABRIR - SOLTAR");
    }
    else if (cerrar)
    {
        intensidad = RT;
        Serial.print("S6 PINZA | CERRAR - SUJETAR");
    }
    else
    {
        return;
    }

    // Calcular velocidad proporcional.
    float velocidad =
        (intensidad - ZONA_MUERTA_GATILLO)
        * 100.0f
        / (1023 - ZONA_MUERTA_GATILLO);

    velocidad = constrain(velocidad, 0.0f, 100.0f);

    // RB tambien modifica la velocidad de la pinza.
    velocidad = velocidad * factorVelocidad;

    Serial.printf(" | Velocidad: %.1f%%\n",
                  velocidad);
}


// ==================================================
// 9. CONTROL MANUAL HIBRIDO
// ==================================================

void controlManual()
{
    // Leer los botones digitales.
    uint16_t botones = mando->buttons();

    // LB selecciona las articulaciones.
    modoOrientacion = (botones & MASK_LB) != 0;

    // RB modifica la velocidad.
    modoPrecision = (botones & MASK_RB) != 0;

    factorVelocidad = modoPrecision ? 0.25f : 1.0f;

    // Leer los cuatro ejes analogicos.
    int LX = mando->axisX();
    int LY = mando->axisY();
    int RX = mando->axisRX();
    int RY = mando->axisRY();

    // Leer los gatillos analogicos.
    int LT = mando->brake();
    int RT = mando->throttle();

    Serial.printf("LB: %d | RB: %d | Factor: %.2f\n",
                  modoOrientacion,
                  modoPrecision,
                  factorVelocidad);

    // Seleccionar las articulaciones.
    if (modoOrientacion)
    {
        Serial.println("CONTROL: ORIENTACION");

        moverServo("S4 INCLINACION", LY);
        moverServo("S5 ROTACION", RX);
    }
    else
    {
        Serial.println("CONTROL: POSICIONAMIENTO");

        moverServo("S1 BASE", LX);
        moverServo("S2 HOMBRO", LY);
        moverServo("S3 CODO", RY);
    }

    // La pinza funciona independientemente de LB.
    controlarPinza(LT, RT);
}


// ==================================================
// 10. MODO GRABACION
// ==================================================

void grabarRutina()
{
    // Por ahora reutilizamos el control manual
    // para posicionar el brazo.

    controlManual();

    // FUTURAS FUNCIONALIDADES:
    // - Capturar posiciones angulares.
    // - Guardar puntos en RAM.
    // - Configurar tiempos de movimiento.
    // - Configurar tiempos de espera.
    // - Guardar la rutina en NVS.
}


// ==================================================
// 11. MODO EJECUCION
// ==================================================

void ejecutarRutina()
{
    // Por ahora no existe una rutina almacenada.
    // Los joysticks permanecen deshabilitados.

    Serial.println("Esperando rutina automatica");

    // FUTURAS FUNCIONALIDADES:
    // - Recuperar puntos almacenados.
    // - Interpolar posiciones.
    // - Ejecutar movimientos.
    // - Controlar tiempos de espera.
    // - Cancelar la rutina.
}


// ==================================================
// 12. EJECUCION DE LA MAQUINA DE ESTADOS
// ==================================================

void ejecutarEstado()
{
    Serial.println("------------------------------");

    // Ejecutar solamente la funcion correspondiente
    // al estado actual del sistema.
    switch (estadoActual)
    {
        case MANUAL:

            Serial.println("ESTADO: MANUAL");
            controlManual();

            break;


        case AUTO_SELECCION:

            Serial.println("ESTADO: AUTO_SELECCION");
            Serial.println("Seleccione un submodo");

            break;


        case AUTO_GRABACION:

            Serial.println("ESTADO: AUTO_GRABACION");
            grabarRutina();

            break;


        case AUTO_EJECUCION:

            Serial.println("ESTADO: AUTO_EJECUCION");
            ejecutarRutina();

            break;
    }
}


// ==================================================
// 13. CONFIGURACION INICIAL
// ==================================================

void setup()
{
    Serial.begin(115200);

    // Configurar los eventos Bluetooth.
    BP32.setup(&mandoConectado,
               &mandoDesconectado);

    BP32.enableVirtualDevice(false);

    Serial.println("==============================");
    Serial.println("BRAZO ROBOTICO V2");
    Serial.println("MAQUINA DE ESTADOS");
    Serial.println("==============================");

    Serial.println("Esperando mando Xbox...");
}


// ==================================================
// 14. BUCLE PRINCIPAL - SUPER LOOP
// ==================================================

void loop()
{
    // Actualizar continuamente la comunicacion.
    bool datosNuevos = BP32.update();

    // Variable para controlar el tiempo de impresion.
    static unsigned long tiempoAnterior = 0;

    // Verificar que el mando este conectado.
    if (mando != nullptr &&
        mando->isConnected() &&
        mando->hasData())
    {
        // Procesar la cruceta cuando llegan datos.
        // No esperamos los 200 ms de impresion.
        if (datosNuevos)
        {
            procesarCruceta();
        }

        // Ejecutar el estado cada 200 ms.
        // Este intervalo es para pruebas seriales.
        if (millis() - tiempoAnterior >= 200)
        {
            tiempoAnterior = millis();

            ejecutarEstado();
        }
    }

    delay(1);
}

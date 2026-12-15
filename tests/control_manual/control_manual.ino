#include <Bluepad32.h>

// ==================================================
// 1. VARIABLES GLOBALES Y CONSTANTES
// ==================================================

// Puntero que almacena la referencia al mando conectado.
// nullptr significa que no tenemos un mando conectado.
ControllerPtr mando = nullptr;

// Mascaras de bits para identificar los botones LB y RB.
const uint16_t MASK_LB = 0x0010;
const uint16_t MASK_RB = 0x0020;

// Zona muerta de los joysticks.
// Evita movimientos involuntarios cerca del centro.
const int ZONA_MUERTA = 100;

// Zona muerta independiente para los gatillos LT y RT.
const int ZONA_MUERTA_GATILLO = 50;

// Banderas booleanas para seleccionar el modo de control.
bool modoOrientacion = false;
bool modoPrecision = false;

// Factor que modifica la velocidad de movimiento.
// 1.00 = velocidad normal.
// 0.25 = velocidad de precision.
float factorVelocidad = 1.0f;


// ==================================================
// 2. CONEXION BLUETOOTH
// ==================================================

// Esta funcion se ejecuta automaticamente cuando
// Bluepad32 detecta la conexion de un mando.
void mandoConectado(ControllerPtr ctl)
{
    mando = ctl;

    Serial.println("MANDO CONECTADO");

    // Mostrar el modelo del mando conectado.
    Serial.printf("Modelo: %s\n",
                  ctl->getModelName().c_str());
}


// Esta funcion se ejecuta cuando el mando se desconecta.
void mandoDesconectado(ControllerPtr ctl)
{
    // Eliminar la referencia al mando desconectado.
    mando = nullptr;

    // Restablecer las banderas.
    modoOrientacion = false;
    modoPrecision = false;
    factorVelocidad = 1.0f;

    // Advertencia de parada simulada.
    Serial.println("MANDO DESCONECTADO");
    Serial.println("DETENER TODOS LOS MOVIMIENTOS");
}


// ==================================================
// 3. ZONA MUERTA
// ==================================================

// Recibe el valor de un joystick y elimina
// los desplazamientos pequenos cercanos al centro.
int zonaMuerta(int valor)
{
    // abs() obtiene el valor absoluto.
    // Permite evaluar valores positivos y negativos.
    if (abs(valor) <= ZONA_MUERTA)
    {
        return 0;
    }

    // Si supera la zona muerta, conservamos el valor.
    return valor;
}


// ==================================================
// 4. SIMULACION DE MOVIMIENTO DE LOS SERVOS
// ==================================================

// Esta funcion NO mueve un servo fisicamente.
//
// Recibe:
// nombre: articulacion que queremos controlar.
// valor: posicion del eje del joystick.
//
// Calcula la direccion y velocidad solicitada.
void moverServo(const char* nombre, int valor)
{
    // Aplicar la zona muerta.
    valor = zonaMuerta(valor);

    // Si el joystick esta en reposo,
    // no generamos una orden de movimiento.
    if (valor == 0)
    {
        return;
    }

    // Limite del joystick segun su direccion.
    int limite = (valor < 0) ? 512 : 511;

    // Convertir el desplazamiento del joystick
    // a un porcentaje de velocidad entre 0 y 100.
    float velocidad = (abs(valor) - ZONA_MUERTA)
                      * 100.0f
                      / (limite - ZONA_MUERTA);

    // Limitar el porcentaje calculado.
    velocidad = constrain(velocidad, 0.0f, 100.0f);

    // Aplicar el factor de velocidad seleccionado por RB.
    velocidad = velocidad * factorVelocidad;

    // Mostrar el nombre del servo.
    Serial.print(nombre);

    // Determinar la direccion del movimiento.
    if (valor > 0)
    {
        Serial.print(" | POSITIVO");
    }
    else
    {
        Serial.print(" | NEGATIVO");
    }

    // Mostrar la velocidad solicitada.
    Serial.printf(" | Velocidad: %.1f%%\n", velocidad);
}


// ==================================================
// 5. CONTROL INDEPENDIENTE DE LA PINZA
// ==================================================

// LT = abrir la pinza y soltar el objeto.
// RT = cerrar la pinza y sujetar el objeto.
//
// Los gatillos son analogicos.
// Su rango habitual en Bluepad32 es de 0 a 1023.
void controlarPinza(int LT, int RT)
{
    // Comprobar si cada gatillo esta presionado.
    bool abrir = LT > ZONA_MUERTA_GATILLO;
    bool cerrar = RT > ZONA_MUERTA_GATILLO;

    // Si ambos gatillos estan presionados,
    // existen dos instrucciones contradictorias.
    // Por seguridad no solicitamos movimiento.
    if (abrir && cerrar)
    {
        Serial.println("S6 PINZA | DETENIDA");
        Serial.println("LT Y RT PRESIONADOS");
        return;
    }

    // Variable para almacenar la intensidad del gatillo.
    int intensidad = 0;

    // Evaluar la accion solicitada.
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
        // Ningun gatillo esta presionado.
        return;
    }

    // Convertir la intensidad del gatillo
    // a un porcentaje de velocidad.
    float velocidad =
        (intensidad - ZONA_MUERTA_GATILLO)
        * 100.0f
        / (1023 - ZONA_MUERTA_GATILLO);

    velocidad = constrain(velocidad, 0.0f, 100.0f);

    // RB tambien afecta la velocidad de la pinza.
    velocidad = velocidad * factorVelocidad;

    Serial.printf(" | Velocidad: %.1f%%\n", velocidad);
}


// ==================================================
// 6. LOGICA PRINCIPAL DEL CONTROL MANUAL
// ==================================================

void controlManual()
{
    // Leer el registro de botones del mando.
    uint16_t botones = mando->buttons();

    // Aplicar AND bit a bit para extraer
    // individualmente el estado de LB y RB.
    modoOrientacion = (botones & MASK_LB) != 0;
    modoPrecision = (botones & MASK_RB) != 0;

    // Operador ternario:
    // Si RB esta presionado, utilizar el 25%.
    // En caso contrario, utilizar el 100%.
    factorVelocidad = modoPrecision ? 0.25f : 1.0f;


    // ----------------------------------------------
    // LECTURA DE LOS JOYSTICKS
    // ----------------------------------------------

    int LX = mando->axisX();   // Izquierdo horizontal
    int LY = mando->axisY();   // Izquierdo vertical

    int RX = mando->axisRX();  // Derecho horizontal
    int RY = mando->axisRY();  // Derecho vertical


    // ----------------------------------------------
    // LECTURA DE LOS GATILLOS
    // ----------------------------------------------

    int LT = mando->brake();     // Gatillo izquierdo
    int RT = mando->throttle();  // Gatillo derecho


    // ----------------------------------------------
    // MOSTRAR ESTADO GENERAL DEL SISTEMA
    // ----------------------------------------------

    Serial.println("--------------------------------");

    Serial.printf("Botones: 0x%04X\n", botones);

    Serial.printf("LB: %d | RB: %d\n",
                  modoOrientacion,
                  modoPrecision);

    Serial.printf("Factor de velocidad: %.2f\n",
                  factorVelocidad);


    // ----------------------------------------------
    // SELECCION DE ARTICULACIONES MEDIANTE LB
    // ----------------------------------------------

    if (modoOrientacion)
    {
        // LB presionado:
        // Controlamos las articulaciones de la muneca.

        Serial.println("MODO: ORIENTACION");

        moverServo("S4 INCLINACION", LY);
        moverServo("S5 ROTACION", RX);
    }
    else
    {
        // LB liberado:
        // Controlamos las articulaciones principales.

        Serial.println("MODO: POSICIONAMIENTO");

        moverServo("S1 BASE", LX);
        moverServo("S2 HOMBRO", LY);
        moverServo("S3 CODO", RY);
    }


    // ----------------------------------------------
    // CONTROL INDEPENDIENTE DE LA PINZA
    // ----------------------------------------------

    // Esta funcion se encuentra fuera del if-else.
    // Por lo tanto, funciona en ambos modos.
    controlarPinza(LT, RT);
}


// ==================================================
// 7. CONFIGURACION INICIAL DEL ESP32
// ==================================================

void setup()
{
    // Inicializar la comunicacion serial.
    Serial.begin(115200);

    // Configurar las funciones de conexion
    // y desconexion de Bluepad32.
    BP32.setup(&mandoConectado,
               &mandoDesconectado);

    // Deshabilitar dispositivos virtuales.
    BP32.enableVirtualDevice(false);

    Serial.println("CONTROL MANUAL V1");
    Serial.println("CONTROL HIBRIDO");
    Serial.println("Esperando mando Xbox...");
}


// ==================================================
// 8. BUCLE PRINCIPAL
// ==================================================

void loop()
{
    // Actualizar la comunicacion Bluetooth.
    BP32.update();

    // Variable estatica que conserva su valor
    // entre las diferentes ejecuciones del loop.
    static unsigned long tiempoAnterior = 0;

    // Comprobar que existe un mando conectado
    // y que contiene datos disponibles.
    if (mando != nullptr &&
        mando->isConnected() &&
        mando->hasData())
    {
        // Ejecutar la prueba cada 200 milisegundos.
        // Evita saturar el monitor serial.
        if (millis() - tiempoAnterior >= 200)
        {
            tiempoAnterior = millis();

            // Ejecutar la logica del control manual.
            controlManual();
        }
    }

    // Pequena pausa para permitir otras tareas.
    delay(1);
}
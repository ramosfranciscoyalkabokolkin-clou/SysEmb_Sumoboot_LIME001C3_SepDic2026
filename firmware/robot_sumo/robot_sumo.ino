
#define CUSTOM_SETTINGS
#define INCLUDE_GAMEPAD_MODULE
#include <DabbleESP32.h>

// Pines del driver MX1508
const int IN1 = 2;
const int IN2 = 1;
const int IN3 = 4;
const int IN4 = 3;

// Estados del robot
enum Movimiento {
  DETENIDO,
  ADELANTE,
  ATRAS,
  IZQUIERDA,
  DERECHA
};

Movimiento movimientoActual = DETENIDO;
Movimiento movimientoAnterior = DETENIDO;

// Detener motores
void detenerMotores() {
  digitalWrite(IN1, LOW);
  digitalWrite(IN2, LOW);
  digitalWrite(IN3, LOW);
  digitalWrite(IN4, LOW);
}

// Aplicar movimiento seleccionado
void controlarMotores(Movimiento movimiento) {

  switch (movimiento) {

    case ADELANTE:
      digitalWrite(IN1, LOW);
      digitalWrite(IN2, HIGH);
      digitalWrite(IN3, HIGH);
      digitalWrite(IN4, LOW);
      break;

    case ATRAS:
      digitalWrite(IN1, HIGH);
      digitalWrite(IN2, LOW);
      digitalWrite(IN3, LOW);
      digitalWrite(IN4, HIGH);
      break;

    case IZQUIERDA:
      digitalWrite(IN1, LOW);
      digitalWrite(IN2, HIGH);
      digitalWrite(IN3, LOW);
      digitalWrite(IN4, HIGH);
      break;

    case DERECHA:
      digitalWrite(IN1, HIGH);
      digitalWrite(IN2, LOW);
      digitalWrite(IN3, HIGH);
      digitalWrite(IN4, LOW);
      break;

    case DETENIDO:
    default:
      detenerMotores();
      break;
  }
}

// Mostrar cambios de estado
void registrarMovimiento(Movimiento movimiento) {

  if (movimiento != movimientoAnterior) {

    switch (movimiento) {
      case ADELANTE:
        Serial.println("Robot: AVANZANDO");
        break;

      case ATRAS:
        Serial.println("Robot: RETROCEDIENDO");
        break;

      case IZQUIERDA:
        Serial.println("Robot: GIRANDO A LA IZQUIERDA");
        break;

      case DERECHA:
        Serial.println("Robot: GIRANDO A LA DERECHA");
        break;

      case DETENIDO:
      default:
        Serial.println("Robot: DETENIDO");
        break;
    }

    movimientoAnterior = movimiento;
  }
}

void setup() {

  Serial.begin(115200);

  pinMode(IN1, OUTPUT);
  pinMode(IN2, OUTPUT);
  pinMode(IN3, OUTPUT);
  pinMode(IN4, OUTPUT);

  detenerMotores();

  Dabble.begin("Sumobot_C3");

  Serial.println("Sistema de control iniciado");
  Serial.println("Esperando conexion BLE...");
}

void loop() {

  Dabble.processInput();

  // Selección del movimiento
  if (GamePad.isUpPressed()) {
    movimientoActual = ADELANTE;
  }
  else if (GamePad.isDownPressed()) {
    movimientoActual = ATRAS;
  }
  else if (GamePad.isLeftPressed()) {
    movimientoActual = IZQUIERDA;
  }
  else if (GamePad.isRightPressed()) {
    movimientoActual = DERECHA;
  }
  else {
    movimientoActual = DETENIDO;
  }

  controlarMotores(movimientoActual);
  registrarMovimiento(movimientoActual);
}

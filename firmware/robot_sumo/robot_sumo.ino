
/*
 * PROYECTO: MINI ROBOT SUMO
 * Equipo: Yalkab, Emiliano y Ulises
 *
 * Microcontrolador: ESP32-C3 Super Mini
 * Driver de motores: MX1508
 * Comunicación: Bluetooth BLE mediante Dabble
 *
 * Pines:
 * IN1 = GPIO 2
 * IN2 = GPIO 1
 * IN3 = GPIO 4
 * IN4 = GPIO 3
 */

#define CUSTOM_SETTINGS
#define INCLUDE_GAMEPAD_MODULE

#include <DabbleESP32.h>

// Configuracion de pines del driver MX1508
const int IN1 = 2;
const int IN2 = 1;
const int IN3 = 4;
const int IN4 = 3;

// Detener motores
void detenerMotores() {
  digitalWrite(IN1, LOW);
  digitalWrite(IN2, LOW);
  digitalWrite(IN3, LOW);
  digitalWrite(IN4, LOW);
}

// Movimiento hacia adelante
void moverAdelante() {
  digitalWrite(IN1, LOW);
  digitalWrite(IN2, HIGH);
  digitalWrite(IN3, HIGH);
  digitalWrite(IN4, LOW);
}

// Movimiento hacia atras
void moverAtras() {
  digitalWrite(IN1, HIGH);
  digitalWrite(IN2, LOW);
  digitalWrite(IN3, LOW);
  digitalWrite(IN4, HIGH);
}

// Giro hacia la izquierda
void girarIzquierda() {
  digitalWrite(IN1, LOW);
  digitalWrite(IN2, HIGH);
  digitalWrite(IN3, LOW);
  digitalWrite(IN4, HIGH);
}

// Giro hacia la derecha
void girarDerecha() {
  digitalWrite(IN1, HIGH);
  digitalWrite(IN2, LOW);
  digitalWrite(IN3, HIGH);
  digitalWrite(IN4, LOW);
}

void setup() {
  Serial.begin(115200);

  // Configuracion de salidas
  pinMode(IN1, OUTPUT);
  pinMode(IN2, OUTPUT);
  pinMode(IN3, OUTPUT);
  pinMode(IN4, OUTPUT);

  // Estado inicial seguro
  detenerMotores();

  // Inicializacion de Dabble
  Dabble.begin("Sumobot_C3");
}

void loop() {
  Dabble.processInput();

  if (GamePad.isUpPressed()) {
    moverAdelante();
  }
  else if (GamePad.isDownPressed()) {
    moverAtras();
  }
  else if (GamePad.isLeftPressed()) {
    girarIzquierda();
  }
  else if (GamePad.isRightPressed()) {
    girarDerecha();
  }
  else {
    detenerMotores();
  }
}

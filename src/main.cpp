// ============================================
// PRACTICA 4C - Reloj Digital con RTOS
// ESP32-S3 - PlatformIO
// ============================================

#include <Arduino.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/queue.h"
#include "freertos/semphr.h"

// -----------------------------------------------
// DEFINICIÓN DE PINES
// -----------------------------------------------
#define LED_SEGUNDOS   2   // Parpadea cada segundo
#define LED_MODO       4   // Se enciende en modo ajuste
#define BTN_MODO      16   // Cambia entre modos
#define BTN_INCREMENTO 17  // Incrementa valor en modo ajuste

// -----------------------------------------------
// VARIABLES DEL RELOJ
// volatile porque las modifican varias tareas
// -----------------------------------------------
volatile int horas    = 0;
volatile int minutos  = 0;
volatile int segundos = 0;
volatile int modo     = 0; // 0=normal, 1=ajuste horas, 2=ajuste minutos

// -----------------------------------------------
// RECURSOS FREERTOS
// -----------------------------------------------
QueueHandle_t     botonQueue;
SemaphoreHandle_t relojMutex;

// Estructura para eventos de botones
typedef struct {
  uint8_t  boton;
  uint32_t tiempo;
} EventoBoton;

// -----------------------------------------------
// PROTOTIPOS DE TAREAS
// -----------------------------------------------
void TareaReloj               (void *pvParameters);
void TareaLecturaBotones      (void *pvParameters);
void TareaActualizacionDisplay(void *pvParameters);
void TareaControlLEDs         (void *pvParameters);

// -----------------------------------------------
// INTERRUPCIÓN DE BOTONES (ISR)
// IRAM_ATTR = se ejecuta desde RAM, más rápido
// -----------------------------------------------
void IRAM_ATTR ISR_Boton(void *arg) {
  uint8_t numeroPulsador = (uint32_t)arg;

  EventoBoton evento;
  evento.boton  = numeroPulsador;
  evento.tiempo = xTaskGetTickCountFromISR();

  // Envía el evento a la cola desde la interrupción
  xQueueSendFromISR(botonQueue, &evento, NULL);
}

// -----------------------------------------------
// SETUP
// -----------------------------------------------
void setup() {
  Serial.begin(115200);
  Serial.println("=== Reloj Digital RTOS iniciado ===");

  // Configurar pines
  pinMode(LED_SEGUNDOS,    OUTPUT);
  pinMode(LED_MODO,        OUTPUT);
  pinMode(BTN_MODO,        INPUT_PULLUP);
  pinMode(BTN_INCREMENTO,  INPUT_PULLUP);

  // Crear cola (capacidad 10 eventos) y mutex
  botonQueue  = xQueueCreate(10, sizeof(EventoBoton));
  relojMutex  = xSemaphoreCreateMutex();

  // Configurar interrupciones para los botones
  attachInterruptArg(BTN_MODO,        ISR_Boton, (void*)BTN_MODO,        FALLING);
  attachInterruptArg(BTN_INCREMENTO,  ISR_Boton, (void*)BTN_INCREMENTO,  FALLING);

  // Crear tarea reloj - prioridad 1
  xTaskCreate(
    TareaReloj,
    "RelojTask",
    2048,
    NULL,
    1,
    NULL
  );

  // Crear tarea botones - prioridad 2 (más alta, respuesta rápida)
  xTaskCreate(
    TareaLecturaBotones,
    "BotonesTask",
    2048,
    NULL,
    2,
    NULL
  );

  // Crear tarea display - prioridad 1
  xTaskCreate(
    TareaActualizacionDisplay,
    "DisplayTask",
    2048,
    NULL,
    1,
    NULL
  );

  // Crear tarea LEDs - prioridad 1
  xTaskCreate(
    TareaControlLEDs,
    "LEDsTask",
    1024,
    NULL,
    1,
    NULL
  );
}

// Loop vacío, todo lo hacen las tareas
void loop() {
  vTaskDelay(portMAX_DELAY);
}

// -----------------------------------------------
// TAREA 1: Actualiza el tiempo cada segundo
// -----------------------------------------------
void TareaReloj(void *pvParameters) {
  TickType_t xLastWakeTime;
  const TickType_t xPeriod = pdMS_TO_TICKS(1000); // 1 segundo exacto

  xLastWakeTime = xTaskGetTickCount();

  for (;;) {
    // Espera exactamente 1 segundo desde la última ejecución
    vTaskDelayUntil(&xLastWakeTime, xPeriod);

    // Toma el mutex para modificar variables del reloj
    if (xSemaphoreTake(relojMutex, portMAX_DELAY) == pdTRUE) {

      // Solo actualiza en modo normal (modo 0)
      if (modo == 0) {
        segundos++;
        if (segundos >= 60) {
          segundos = 0;
          minutos++;
          if (minutos >= 60) {
            minutos = 0;
            horas++;
            if (horas >= 24) {
              horas = 0;
            }
          }
        }
      }

      xSemaphoreGive(relojMutex); // Libera el mutex
    }
  }
}

// -----------------------------------------------
// TAREA 2: Lee botones desde la cola
// -----------------------------------------------
void TareaLecturaBotones(void *pvParameters) {
  EventoBoton evento;
  uint32_t ultimoTiempoBoton = 0;
  const uint32_t debounceTime = pdMS_TO_TICKS(300); // Anti-rebote 300ms

  for (;;) {
    // Espera hasta que llegue un evento de botón
    if (xQueueReceive(botonQueue, &evento, portMAX_DELAY) == pdPASS) {

      // Anti-rebote: comprueba que pasaron 300ms desde el último click
      if ((evento.tiempo - ultimoTiempoBoton) >= debounceTime) {

        if (xSemaphoreTake(relojMutex, portMAX_DELAY) == pdTRUE) {

          if (evento.boton == BTN_MODO) {
            // Cambia modo: 0 → 1 → 2 → 0
            modo = (modo + 1) % 3;
            Serial.printf("Modo cambiado a: %d\n", modo);
          }
          else if (evento.boton == BTN_INCREMENTO) {
            if (modo == 1) { // Ajuste horas
              horas = (horas + 1) % 24;
              Serial.printf("Horas: %d\n", horas);
            }
            else if (modo == 2) { // Ajuste minutos
              minutos = (minutos + 1) % 60;
              segundos = 0; // Reinicia segundos al ajustar minutos
              Serial.printf("Minutos: %d\n", minutos);
            }
          }

          xSemaphoreGive(relojMutex);
        }

        ultimoTiempoBoton = evento.tiempo;
      }
    }
  }
}

// -----------------------------------------------
// TAREA 3: Muestra la hora por el puerto serie
// Solo imprime cuando hay cambios
// -----------------------------------------------
void TareaActualizacionDisplay(void *pvParameters) {
  int horasAnt    = -1;
  int minutosAnt  = -1;
  int segundosAnt = -1;
  int modoAnt     = -1;

  for (;;) {
    if (xSemaphoreTake(relojMutex, portMAX_DELAY) == pdTRUE) {

      bool cambios = (horas    != horasAnt)    ||
                     (minutos  != minutosAnt)  ||
                     (segundos != segundosAnt) ||
                     (modo     != modoAnt);

      if (cambios) {
        Serial.printf("%02d:%02d:%02d", horas, minutos, segundos);

        if      (modo == 0) Serial.println(" [Modo Normal]");
        else if (modo == 1) Serial.println(" [Ajuste Horas]");
        else if (modo == 2) Serial.println(" [Ajuste Minutos]");

        horasAnt    = horas;
        minutosAnt  = minutos;
        segundosAnt = segundos;
        modoAnt     = modo;
      }

      xSemaphoreGive(relojMutex);
    }

    vTaskDelay(pdMS_TO_TICKS(100)); // Revisa cada 100ms
  }
}

// -----------------------------------------------
// TAREA 4: Controla los LEDs
// -----------------------------------------------
void TareaControlLEDs(void *pvParameters) {
  bool estadoLed = false;

  for (;;) {
    if (xSemaphoreTake(relojMutex, portMAX_DELAY) == pdTRUE) {

      // LED segundos: cambia de estado cada segundo
      if (segundos != estadoLed) {
        estadoLed = !estadoLed;
        digitalWrite(LED_SEGUNDOS, estadoLed);
      }

      // LED modo: encendido si estamos en modo ajuste
      digitalWrite(LED_MODO, modo > 0);

      xSemaphoreGive(relojMutex);
    }

    vTaskDelay(pdMS_TO_TICKS(50)); // Revisa cada 50ms
  }
}

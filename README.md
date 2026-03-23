# Práctica 4C — Reloj Digital con RTOS, LEDs y Pulsadores (Versión Completa)

## Descripción

Versión extendida del reloj digital que amplía la práctica anterior con una implementación más robusta y comentada de **FreeRTOS** en ESP32-S3. Esta práctica profundiza en la sincronización entre tareas, el manejo de interrupciones y la gestión de recursos compartidos mediante mutex.

El reloj muestra la hora en formato `HH:MM:SS` por el puerto serie, permite ajustarla con pulsadores físicos y usa LEDs para indicar el estado del sistema en todo momento.

---

## Características

- Reloj en tiempo real con precisión de 1 segundo usando `vTaskDelayUntil()`
- Ajuste de horas y minutos con pulsadores físicos
- 3 modos de operación gestionados por interrupciones
- LED parpadeante sincronizado con los segundos
- LED de modo encendido durante el ajuste
- Anti-rebote por software de 300ms
- Código estructurado con separación clara de responsabilidades por tarea

---

## Tareas RTOS implementadas

| Tarea | Prioridad | Descripción |
|---|---|---|
| `TareaReloj` | 1 | Cuenta el tiempo con periodo exacto de 1 segundo |
| `TareaLecturaBotones` | 2 | Espera eventos en la cola y actualiza el modo o los valores |
| `TareaActualizacionDisplay` | 1 | Imprime por serie solo cuando hay cambios en el reloj |
| `TareaControlLEDs` | 1 | Actualiza los LEDs según segundos y modo actual |

---

## Hardware necesario

| Componente | Cantidad |
|---|---|
| ESP32-S3 | 1 |
| LED indicador de segundos | 1 |
| LED indicador de modo | 1 |
| Resistencias 220Ω | 2 |
| Pulsadores | 2 |
| Cables | varios |
| Protoboard | 1 |

## Conexiones

| ESP32-S3 | Componente |
|---|---|
| GPIO 2 | LED segundos (con resistencia 220Ω) |
| GPIO 4 | LED modo ajuste (con resistencia 220Ω) |
| GPIO 16 | Pulsador MODO → GND |
| GPIO 17 | Pulsador INCREMENTO → GND |

---

## Modos de funcionamiento

| Modo | Valor | Descripción |
|---|---|---|
| Normal | 0 | El reloj avanza automáticamente |
| Ajuste Horas | 1 | Pulsar INC suma 1 hora |
| Ajuste Minutos | 2 | Pulsar INC suma 1 minuto y reinicia segundos |

---

## Salida esperada

```
=== Reloj Digital RTOS iniciado ===
00:00:00 [Modo Normal]
00:00:01 [Modo Normal]
...
Modo cambiado a: 1
00:00:07 [Ajuste Horas]
Horas: 3
03:00:07 [Ajuste Horas]
Modo cambiado a: 2
03:00:07 [Ajuste Minutos]
Minutos: 30
03:30:00 [Ajuste Minutos]
Modo cambiado a: 0
03:30:01 [Modo Normal]
```

---

## Configuración PlatformIO

```ini
[env:esp32-s3-devkitc-1]
platform = espressif32
board = esp32-s3-devkitc-1
framework = arduino
monitor_speed = 115200
```

---

## Estructura del código

```
src/
└── main.cpp        — Código principal con las 4 tareas RTOS
```

---

## Conceptos aprendidos

- Arquitectura multi-tarea con FreeRTOS
- Protección de variables compartidas con **mutex**
- Comunicación ISR → tarea mediante **colas**
- Temporización periódica precisa con `vTaskDelayUntil()`
- Gestión de interrupciones con `IRAM_ATTR`
- Anti-rebote por software en sistemas RTOS

---

## Referencias

- [FreeRTOS Official Docs](https://www.freertos.org/)
- [ESP32 FreeRTOS GitHub](https://github.com/uagaviria/ESP32_FreeRtos)
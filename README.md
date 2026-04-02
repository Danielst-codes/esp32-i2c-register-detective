# ESP32 Register-Level I2C Reader (MPU6050 + LCD1602)

Proyecto embebido en C/C++ sobre ESP32 para leer aceleracion del MPU6050 y mostrarla en una LCD1602 por I2C.

La parte principal del proyecto no es solo leer un sensor, sino implementar y depurar la comunicacion I2C a nivel de registros del periferico ESP32 (sin usar una libreria de alto nivel para la transaccion de lectura).

## Objetivo

- Leer 6 bytes del MPU6050 desde el registro `0x3B` (acelerometro X, Y, Z).
- Convertir los bytes en `int16_t`.
- Mostrar resultados en LCD 16x2.
- Resolver sincronizacion real entre software y hardware usando estado del bus.

## Hardware

- ESP32
- MPU6050 (I2C address `0x68`)
- LCD1602 I2C (I2C address `0x27`)

Pines usados en ESP32:

- SDA: GPIO 21
- SCL: GPIO 22

## Estructura tecnica

En `src/main.cpp` se define:

- Mapeo de registros I2C del ESP32 (`I2C_CTR_REG`, `I2C_SR_REG`, `I2C_DATA_REG`, `I2C_COMD0..7`).
- Funcion central `I2C_lector_registro(...)` para construir y ejecutar una transaccion I2C completa.
- Secuencia de comandos I2C:
	- START
	- WRITE (slave + W)
	- WRITE (register address)
	- RESTART
	- WRITE (slave + R)
	- READ multiple bytes
	- STOP

## Problemas reales resueltos

### 1) La LCD no encendia

Problema:

- La pantalla no mostraba nada y parecia sin actividad.

Causa:

- Cableado/diagrama no alineado con la configuracion real del ESP32 (SDA/SCL).

Solucion:

- Validacion del circuito en simulador y correccion del conexionado para SDA 21 y SCL 22.

---

### 2) Lecturas congeladas (siempre los mismos valores)

Problema:

- El sensor devolvia datos repetidos.

Causa:

- Falta de sincronizacion: el software leia antes de que terminara la transaccion I2C.

Solucion:

- Uso de `BUS_BUSY` (bit 4 de `I2C_SR_REG`) para esperar correctamente:
	- esperar a que el bus se ponga ocupado (`1`),
	- esperar a que vuelva a libre (`0`),
	- leer FIFO solo al final.

---

### 3) Desbordamiento de comandos por enfoque con `for`

Problema:

- Al expandir comandos en bucle, se terminaban generando indices fuera de los comandos validos (`COMD0..COMD7`).

Causa:

- Intento de mapear cada byte de lectura a comandos adicionales en lugar de usar cantidad de bytes dentro del comando READ.

Solucion:

- `COMD5`: lectura de `len - 1` bytes con ACK.
- `COMD6`: lectura del ultimo byte con NACK.
- `COMD7`: STOP.

Esto permite lecturas de longitud variable sin salirte del limite de comandos.

## Flujo del programa

1. Inicializa Serial, I2C y LCD.
2. Despierta el MPU6050 escribiendo `0x00` en `0x6B`.
3. En loop:
	 - ejecuta lectura I2C por registros,
	 - convierte bytes a `int16_t`,
	 - muestra X/Y/Z en LCD,
	 - maneja timeout y errores de bus.

START → WRITE(SLA+W) → WRITE(REG_ADDR) → RESTART → WRITE(SLA+R) → READ(n-1,ACK) → READ(1,NACK) → STOP
 ↑       COMD0            COMD1-2         COMD3      COMD4          COMD5              COMD6           COMD7

## Build y carga

Con PlatformIO:

```bash
platformio run
platformio run --target upload
```

Monitor serie (si quieres depurar):

```bash
platformio device monitor -b 115200
```
## Esquema electrico 
<img width="939" height="489" alt="esquema_electrico" src="https://github.com/user-attachments/assets/fe434f60-616c-4208-bfc8-d00982358521" />


## Estrategias de Debugging

Durante el desarrollo sin acceso directo a Serial Monitor en el simulador, se uso un **LED en GPIO 2** como indicador visual del estado:

- LED **encendido** (HIGH): lectura I2C exitosa, datos validos
- LED **apagado** (LOW): error en transaccion I2C o timeout en BUS_BUSY

Esto permitio validar en tiempo real si el periferico estaba funcionando sin necesidad de output serial:

```cpp
const int ledPin = 2;

if (datos != NULL) {
    digitalWrite(ledPin, HIGH);  // Exito
} else {
    digitalWrite(ledPin, LOW);   // Error
}
```

Este enfoque es practico en embebidos cuando no tienes visibilidad de consola y demuestra como improvisar herramientas de debugging con recursos limitados.

## Lo que demuestra este proyecto

- Programacion embebida a bajo nivel con registros de periferico.
- Depuracion de sincronizacion hardware/software.
- Entendimiento practico del protocolo I2C (ACK/NACK, START/RESTART/STOP).
- Resolucion de bugs reales de integracion (bus, comandos, conversion de datos).
- Pensamiento creativo en debugging: usar componentes disponibles (LED) como herramientas diagnosticas.

## Mejoras futuras

- Separar driver I2C en modulo propio (`i2c_driver.c/.h`) para reutilizacion.
- Anadir timeout mas robusto con contador temporal basado en micros().

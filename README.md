# SANITAS — Sistema de Monitoreo Biomédico IoT

## Descripción del proyecto

SANITAS es un prototipo de dispositivo wearable basado en ESP32, diseñado para monitorear variables biomédicas como frecuencia cardiaca, saturación de oxígeno (SpO₂), temperatura y movimiento.

El objetivo es desarrollar un sistema que permita visualizar estas mediciones de manera remota y generar alertas ante posibles situaciones de riesgo.

## Sensores utilizados

| Sensor | Función | Estado |
|---|---|---|
| MAX30102 | Frecuencia cardiaca y estimación de SpO₂ | Funcionando |
| MPU6050 | Acelerómetro y detección de impactos | Funcionando |
| MLX90614 | Medición infrarroja de temperatura superficial | Funcionando |
| OLED SSD1306 | Visualización de mediciones y alertas | Funcionando |


El sistema contempla los siguientes componentes:

| Componente | Función |
|---|---|
| ESP32 DevKit | Microcontrolador principal del sistema |
| MAX30102 | Medición de frecuencia cardiaca y SpO₂ |
| MPU6050 | Medición de aceleración y detección de impactos |
| MLX90614 | Medición infrarroja de temperatura superficial |
| OLED SSD1306 | Visualización de mediciones y alertas |
| Batería LiPo 3.7 V | Alimentación portátil del wearable |
| TP4056 | Módulo de carga de la batería LiPo |
| Regulador de voltaje | Adecuación del voltaje para los componentes |
| Protoboard | Montaje y conexión de los circuitos |
| Cables Dupont | Conexión eléctrica entre los componentes |

Hasta el momento se ha comprobado la adquisición de datos mediante ESP32 y su conexión Wi-Fi. La integración con MQTT, la base de datos y el dashboard corresponde a etapas posteriores.

## Avances de la Etapa 2

### 1. Lectura del sensor MAX30102

Se logró establecer comunicación I²C entre el sensor MAX30102 y el ESP32 mediante los pines D21 (SDA) y D22 (SCL).

Durante las pruebas se obtuvieron lecturas de las señales infrarroja (IR) y roja (Red).

**Resultados observados:**


| Condición | IR | Red |
|---|---:|---:|
| Sin dedo | 548–674 | 749–776 |
| Con dedo | 115590–123163 | 108702–112645 |


### Evidencia de lectura MAX30102

![Lecturas IR y Red](./MAX30102_serial.jpeg)


Estos resultados muestran una respuesta significativa de ambas señales al colocar el dedo sobre el sensor.

También se realizaron pruebas experimentales de estimación de frecuencia cardiaca y SpO₂. Sin embargo, estas mediciones todavía requieren ajustes y validación.


### Montaje físico del sensor MAX30102

Fotografía del sensor MAX30102 conectado al ESP32 mediante comunicación I2C.

![Conexión MAX30102](./conexionMAX30102.jpeg)



### 2. Lectura del MPU6050

Se logró obtener información de aceleración en los ejes X, Y y Z mediante comunicación I²C con el ESP32.

Estas mediciones servirán como base para desarrollar un algoritmo de detección de posibles caídas.

**Evidencia:** agregar captura de las aceleraciones en el Monitor Serie.

### 3. Sensor de temperatura

Se realizaron pruebas iniciales con el MLX90614, pero no fue posible establecer comunicación con el sensor.

Se contempla evaluar el LM35 como alternativa para la adquisición inicial de temperatura.

**Estado:** pendiente de integración y validación.

### 4. Pruebas de conectividad Wi-Fi

Se consiguió conectar el ESP32 a una red Wi-Fi y obtener una dirección IP local.

### Conexión Wi-Fi del ESP32

Se realizó una prueba de conexión inalámbrica del ESP32 a una red Wi-Fi, obteniendo una dirección IP local que permitió comprobar su incorporación a la red.

![ESP32 conectado](./ESPconectado.jpeg)


También se realizó una prueba de conectividad mediante el comando ping.

#### Prueba de conectividad mediante ping

Se realizó una prueba de comunicación entre la computadora y el ESP32 mediante el comando ping, obteniendo respuestas exitosas dentro de la red local.

![Ping exitoso](./pingcorrecto.jpeg)

**Resultado registrado:**

- Dirección IP: 192.168.0.114
- Respuesta del ping: 32 bytes
- Tiempo de respuesta: 132 ms
- TTL: 64

Estas pruebas permitieron comprobar la comunicación del ESP32 dentro de la red local.

**Evidencias:**
- Captura del Monitor Serie mostrando la conexión y la IP.
- Captura del ping exitoso.

### #5 Sensor de temperatura MLX90614

Se realizaron pruebas de funcionamiento del sensor MLX90614 conectado al ESP32 mediante comunicación I2C.

Se obtuvieron lecturas de temperatura ambiente y temperatura del objeto, comprobando la respuesta del sensor ante cambios de temperatura.

**Evidencia del sensor conectado al ESP32:**

![Lectura de temperatura MLX90614](conexionestemperatura.jpeg)

**Evidencia de lectura del sensor:**

![Conexión física MLX90614](temperaturaserial.jpeg)

### 6. Observaciones del MAX30102

Durante las pruebas se observaron pequeñas fluctuaciones en las señales IR y Red, así como variaciones importantes en las primeras estimaciones de frecuencia cardiaca.

Estas variaciones pueden estar relacionadas con el movimiento del dedo, la presión aplicada sobre el sensor y las condiciones de iluminación.

Se realizaron pruebas con promedios para reducir las fluctuaciones, aunque todavía es necesario mejorar la estabilidad y validar las mediciones.

## Diseño y montaje del prototipo

### Diagrama de conexiones
## Diseño y montaje del prototipo

### Diagrama de conexiones
![Diagrama de conexiones](DiagramaCone.jpeg)

### Diseño de PCB
![Diseño de PCB](PCB.jpeg)

### Montaje en protoboard
![Montaje en protoboard](Protoboard.jpeg)

## Dashboard de monitoreo - Grafana

Se implementó un dashboard en Grafana para visualizar las mediciones obtenidas por los sensores de SANITAS, consultar su comportamiento histórico y monitorear las alertas generadas.

### Evidencias del dashboard

## Dashboard de monitoreo - Grafana

Se implementó un dashboard en Grafana para visualizar las mediciones de SANITAS, consultar su comportamiento histórico y monitorear las alertas generadas.

### Dashboard general
![Dashboard SANITAS](Grafana.png)

### Visualización de mediciones
![Dashboard SANITAS 2](Grafana2.png)

### Historial y monitoreo
![Dashboard SANITAS 3](Grafana3.png)

## Notificaciones mediante ntfy

SANITAS utiliza ntfy para enviar notificaciones al cuidador cuando se detectan anomalías en las mediciones o eventos de impacto. Las alertas se reciben en el dispositivo móvil para facilitar el seguimiento de los eventos detectados.

### Evidencia de notificaciones

![Notificaciones de SANITAS mediante ntfy](ntfysann.png)

## Uso del prototipo SANITAS

Se muestra el prototipo físico de SANITAS durante su funcionamiento, integrando los sensores y componentes electrónicos para realizar el monitoreo de las variables fisiológicas y la detección de impactos.

![Prototipo SANITAS en funcionamiento](SanitasUsado.jpeg)



## Estado actual del proyecto

Actualmente, SANITAS cuenta con un prototipo funcional que integra los sensores MAX30102, MPU6050 y MLX90614 con un microcontrolador ESP32.

Se logró implementar la adquisición y procesamiento de mediciones de frecuencia cardiaca, saturación de oxígeno, temperatura superficial y aceleración. Asimismo, se desarrolló un mecanismo de detección de impactos mediante un umbral experimental de 2.0 g de aceleración dinámica.

El sistema cuenta con comunicación Wi-Fi para transmitir las mediciones mediante solicitudes HTTP a un servidor local, donde PHP procesa la información y la almacena en MariaDB.

También se implementó un sistema de alertas mediante ntfy, que permite notificar al cuidador cuando se detectan condiciones fuera de los umbrales establecidos.

Adicionalmente, se integró una pantalla OLED SSD1306 para visualizar las mediciones directamente en el dispositivo y un dashboard en Grafana para consultar el comportamiento histórico de las variables monitoreadas, incluyendo valores mínimos, máximos, promedios e historial de alertas.

### Funcionalidades implementadas

- [x] Adquisición de datos mediante MAX30102, MPU6050 y MLX90614.
- [x] Procesamiento de frecuencia cardiaca y SpO2.
- [x] Medición de temperatura superficial.
- [x] Detección experimental de impactos mediante aceleración dinámica.
- [x] Comunicación inalámbrica mediante Wi-Fi y HTTP.
- [x] Almacenamiento de mediciones y alertas en MariaDB.
- [x] Notificaciones al cuidador mediante ntfy.
- [x] Visualización local mediante pantalla OLED SSD1306.
- [x] Monitoreo histórico mediante dashboards de Grafana.
- [x] Generación de estructuras JSON mediante ArduinoJson.

### Próximas mejoras

- Continuar con pruebas de funcionamiento y calibración de sensores.
- Evaluar los umbrales de detección de anomalías.
- Mejorar la confiabilidad de la detección de impactos.
- Optimizar la autonomía energética del dispositivo.
- Continuar mejorando la visualización y el monitoreo de datos.

**Estado:** Prototipo funcional en etapa de pruebas y validación.

> **Nota:** SANITAS es un prototipo académico de monitoreo y no constituye un dispositivo médico certificado ni sustituye una evaluación médica.

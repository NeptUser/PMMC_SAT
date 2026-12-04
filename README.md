# 🛰️ PMMC SAT: CanSat com ESP32

![Status](https://img.shields.io/badge/status-conclu%C3%ADdo-brightgreen) ![ESP32](https://img.shields.io/badge/ESP32-E7352C?logo=espressif&logoColor=white) ![PlatformIO](https://img.shields.io/badge/PlatformIO-F5822A?logo=platformio&logoColor=white)

Firmware de um CanSat educacional baseado em **ESP32**. Ele coleta dados ambientais, grava tudo em CSV na memória interna e transmite em tempo real por Wi-Fi para um aplicativo.

## Funcionalidades

- Sensores: **BME280** (temperatura, umidade, pressão e altitude), **GUVA-S12SD** (índice UV) e **MQ-135** (qualidade do ar)
- Agendamento cooperativo de tarefas com **TaskScheduler** (leitura, gravação, envio e LED)
- Gravação em lote no **LittleFS** (`/data.csv`)
- Wi-Fi em **modo Access Point** (SSID `CanSat`, IP `192.168.4.1`)

## Endpoints HTTP

| Rota | Função |
| --- | --- |
| `/start` | Inicia a coleta |
| `/stop` | Encerra a coleta |
| `/live` | Última leitura: `tempo,altitude,temperatura,pressão,umidade,UV,ar` |
| `/download` | Baixa o arquivo CSV completo |
| `/delete` | Apaga o arquivo de dados |

## Pinagem

| Sinal | GPIO |
| --- | --- |
| I²C SDA / SCL | 21 / 22 |
| UV (GUVA-S12SD) | 34 |
| MQ-135 | 35 |
| LED de status | 2 |

## Como compilar

```bash
pio run -t upload
pio device monitor    # 115200 baud
```

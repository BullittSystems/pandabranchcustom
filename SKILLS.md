This repository contains custom ESP-IDF and ESPHome firmware for the Panda Branch Plus board.

The board specs are taken from https://neo.bttwiki.com/en/docs/panda-series/module/panda-branch-plus/:

- Board dimensions: 180 × 20 mm
- Package dimensions: 256 × 124.5 × 63 mm
- Power input: 24 V DC, 5.5 × 2.1 mm connector
- Type-C outputs: 5V-OUT 1 to 5V-OUT 4 provide 5 V / 1.5 A each. 5V-OUT 5 provides 5 V / 5 A.
- 2-pin MX3.0 outputs: Five 24 V ports, 2 A each
- Wireless connectivity: ESP32-S3 module with Wi-Fi support
- Protection: ESD, overcurrent, and short-circuit protection

The goal of this project is to provide clean, open-source custom firmware (ESP-IDF and ESPHome) for controlling the board's power outputs and monitoring faults over Wi-Fi.

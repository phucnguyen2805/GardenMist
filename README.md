## Cấu trúc repo
- `src/`, `include/` … : Firmware ESP32 (PlatformIO)
- `diagram.json`, `wokwi.toml` : Mô phỏng Wokwi
- `node-red/` : Flow Node-RED (Automation Rule + Dashboard)

## Chạy nhanh
1. Firmware: mở bằng PlatformIO / Wokwi.
2. Node-RED: Import `node-red/flows_GardenMist.json` → Deploy.
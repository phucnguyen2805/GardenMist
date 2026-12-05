# Node-RED – GardenMist

## Nội dung
- `flows_GardenMist.json`: toàn bộ flow Middleware (Automation Rule) + Application (Dashboard).

## Cách import
1. Mở Node-RED → menu ☰ → Import.
2. Chọn file `flows_GardenMist.json` → Import.
3. Deploy.

## Broker / Topic
- Broker: `broker.emqx.io:1883`
- Uplink: `garden/mist/status` (và temp, rain nếu có)
- Downlink: `garden/mist/cmd`  payload `{"action":"on"|"off"|"auto"}`

## Yêu cầu
- Node-RED + node-red-dashboard (hoặc Dashboard 2.0) đã cài.
- MQTT broker public (emqx) hoặc broker riêng.
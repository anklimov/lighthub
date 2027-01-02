# LightHub Studio quick start

**English** · [Русский](lighthub_studio.md) · [Documentation](../README.en.md)

LightHub Studio is a visual editor for Home Assistant. The diagram and JSON show the same project. Studio stores versions; the controller runs the automation even if Home Assistant goes offline. This guide covers Studio 1.6 and includes Russian labels to help you find the controls.

## Try it without hardware

You need administrator access to Home Assistant with Supervisor and the app store on `amd64` or `aarch64`. Installation requires internet access. Home Assistant Container without Supervisor does not include the store.

1. [Add the Studio repository](https://my.home-assistant.io/redirect/supervisor_add_addon_repository/?repository_url=https%3A%2F%2Fgithub.com%2Fanklimov%2Flighthub-studio), or add `https://github.com/anklimov/lighthub-studio` under **Settings → Apps → App store → ⋮ → Repositories**. Install **LightHub Studio**, start it and open the web UI.
2. Create a draft from the button-to-light example and open the split view (**Новый проект → Кнопка → свет → Создать черновик → Вместе**). No board or MQTT broker is required.
3. Input 42 toggles the `door` relay on pin 25. Select the `TOGGLE` connection, change it to `ON` and apply the edit (**Изменить связь**). Look for `"icmd": "ON"` under `click` in JSON. Change it back to `TOGGLE` in JSON and check the diagram.
4. Save a version in Studio. The example lacks your network settings. To use it on a live board, copy the connection into that board's project and check the pin assignments.

![Three CO₂ sensors, a shared ventilation unit and separate dampers in Studio](../reference/images/studio-ventilation.png)

In this larger example, read the diagram from left to right. Each CO₂ sensor tells the controller how much air a room needs. The ventilation block combines the requests and adjusts the central unit and three dampers. Select a block and choose **Только связи узла** to show just its connections.

## Connect a controller

1. Back up the JSON and portal settings before any [firmware update](../hardware/flashing.en.md). Choose a [build with HTTP API v1](../../compiled/README.en.md). The older web UI alone does not establish support.
2. Make sure the Home Assistant host can reach the board over IPv4. Search again (**Повторить поиск**, mDNS) or enter the IP address and HTTP port, usually 80 (**Указать адрес**). Match the MAC address and enter the HTTP/OTA credentials.
3. Select **Подключить → Только снимок → Проверить и импортировать** (Connect → Snapshot only → Check and import). This reads the controller without writing. In **История** (History), check `fw`, the revisions and the saved file size. An empty Flash snapshot does not contain a JSON backup.
4. To integrate an existing channel with Home Assistant, go straight to [publishing](#publish-a-channel-to-home-assistant). No configuration write is needed.

## Save, deploy and recover

**Save** in Studio creates a project version. **Send to controller**, **Apply Studio baseline** and **Restore Flash from snapshot** replace the entire file and disable automatic portal downloads (`get=0`), even if you defer activation. Keep portal-managed boards in snapshot mode.

Before writing, check the MAC, pins and backup. After writing, Studio reads back the saved revision (`saved_etag`). Applying the file loads it into RAM (`active=1`, `etag`). If the connection drops, run **Проверить HTTP** (Check HTTP) and compare both revisions before retrying. To restore, select a previous snapshot of the same board in History.

## Publish a channel to Home Assistant

1. Connect the controller, Studio and the Home Assistant MQTT integration to the same broker. Enable MQTT Discovery. In **Сеть и сервисы** (Network and services), check for recent `$info` and `$state` messages.
2. On the controller card select **Опубликовать канал** (Publish channel). Start with a sensor, choose a name and template, verify the topics and publish.
3. Open the entity in Home Assistant and wait for a fresh reading. Broker acceptance confirms only delivery of the description. Check for duplicate entities if you already use MQTT YAML.

Home Assistant and LightHub now exchange commands and states through the broker. You can stop Studio. For LightSpot, the master publishes status by item name, so give items unique names across nodes on the same master.

## LightSpot and CAN

Enable CAN and MQTT on the master, import its configuration and run **Проверить HTTP**. Look for `can_events:1` in `/api/v1/info` or `$info`. Allow Studio to read `$can`. `can:1` alone is not enough.

1. Group masters sharing one physical bus under the same bus name. Give independent buses different names.
2. Find the new MAC under **Обнаружено в сети** (Discovered devices). Select **Привязать к мастеру** (Bind to master), choose a master, an unused CAN ID from 1 to 255 and a name. Check `can.conf[MAC]`, then add the node to the diagram.
3. Save, send and apply the master's configuration when ready. Wait for a fresh `lookupMAC` confirming the address. The node card shows activity, mode and hardware profile. Free memory requires `metric.FreeHeap` support on both master and node.
4. Publish node channels through the master. Studio checks the active `/ram/` tree before publishing.
5. To query a node, open **Устройства CAN → Обслуживание CAN → Проверить узел** (CAN devices → CAN maintenance → Check node). Queries require `can_node:1`; updates also require `can_ota:1`. Follow the [LightSpot Boot and signed application guide](../../compiled/lightspot-boot/README.en.md).

## ESPHome

Studio 1.6 recognizes ESPHome nodes with `target=2`. In the node's `lighthub` YAML set `discovery_mac` and `controller_id`. Bind the same ID in Studio. Build and update the node with ESPHome.

For a separate panel, wait for a confirmed address, `app` mode and recent activity. On the controlled node's card open **Каналы CAN и привязки ESPHome → Скачать пакет YAML**. The export includes relay, RGB and numeric channels with unique explicit numbers. [Panel and CAN examples](../../esphome/README.en.md) · [YAML import example (RU)](../../esphome/README.md#привязки-панели-из-studio)

## Diagnostics

An authenticated `GET /api/v1/info` should report `api=1` and `busy=0`. If it fails, check the IP and port from the Home Assistant host. For UDP logs, set `syslog_port: 5514` in Studio, restart the app and add `"syslog": ["192.168.1.10", 5514]` to the controller JSON, substituting your Home Assistant address. In **Журнал** (Log), select the board, UDP and a prefix such as `MBUS:`. The severity filter affects only the view.

Back up Home Assistant including Studio data before upgrading Studio. After restarting, check HTTP on the master. [Controller firmware updates](../hardware/flashing.en.md) and [LightSpot CAN updates](../../compiled/lightspot-boot/README.en.md#application-update) are separate operations.

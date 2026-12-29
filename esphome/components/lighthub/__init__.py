"""LightHub protocol 1.1 external component for ESPHome.

CAN, experimental ESP-NOW Packet Interface endpoints and a single dual gateway.
"""

from __future__ import annotations

from esphome import automation
import esphome.codegen as cg
from esphome.components.canbus import CanbusComponent
import esphome.config_validation as cv
from esphome.const import CONF_ID, CONF_MAX_VALUE, CONF_MIN_VALUE
from esphome.components import binary_sensor, light, number, packet_interface, sensor, switch
import esphome.final_validate as fv
from esphome.cpp_generator import MockObj
from esphome.types import ConfigType

DOMAIN = "lighthub"
CODEOWNERS = []

CONF_LIGHTHUB_ID = "lighthub_id"
CONF_CANBUS_ID = "canbus_id"
CONF_CONTROLLER_ID = "controller_id"
CONF_DEVICES = "devices"
CONF_MAC = "mac"
CONF_DEVICE_TIMEOUT = "device_timeout"
CONF_REQUIRE_FRESH_STATUS = "require_fresh_status"
CONF_LOCAL_ITEMS = "local_items"
CONF_LIGHT_ID = "light_id"
CONF_SENSOR_ID = "sensor_id"
CONF_DISCOVERY_MAC = "discovery_mac"
CONF_PEERS = "radio_peers"
CONF_PI = "packet_interface_id"
CONF_ITEM_ID = "item_id"
CONF_SUBITEM = "subitem"
CONF_SUFFIX = "suffix"
CONF_SEND_SUFFIX = "send_suffix"
CONF_STATUS_TIMEOUT = "status_timeout"
CONF_HEARTBEAT_INTERVAL = "heartbeat_interval"
CONF_VALUE_TYPE = "value_type"
CONF_COMMAND = "command"

lighthub_ns = cg.esphome_ns.namespace("lighthub")
LighthubComponent = lighthub_ns.class_("LighthubComponent", cg.Component)
LighthubItemListener = lighthub_ns.class_("LighthubItemListener")
StatusEvent = lighthub_ns.struct("StatusEvent")
MESSAGE_EVENTS = {
    "on_item_status": ("add_status_callback", StatusEvent),
    "on_discovery": ("add_discovery_callback", lighthub_ns.struct("DiscoveryEvent")),
    "on_metric": ("add_metric_callback", lighthub_ns.struct("MetricEvent")),
    "on_capabilities": ("add_capabilities_callback", lighthub_ns.struct("CapabilitiesInfo")),
}
ItemCommandPayload = cg.global_ns.namespace("lighthub_protocol").struct("ItemCommandPayload")
DeviceEvent = lighthub_ns.enum("DeviceEvent", is_class=True)
DEVICE_EVENTS = {
    "on_device_online": "ONLINE",
    "on_device_offline": "OFFLINE",
    "on_device_restart": "RESTART",
    "on_device_mode_change": "MODE_CHANGE",
    "on_device_conflict": "CONFLICT",
    "on_radio_connected": "SESSION_UP",
    "on_radio_disconnected": "SESSION_DOWN",
}
SendCommandAction = lighthub_ns.class_("SendCommandAction", automation.Action)
SetValueAction = lighthub_ns.class_("SetValueAction", automation.Action)
RequestStatusAction = lighthub_ns.class_("RequestStatusAction", automation.Action)
RequestCapabilitiesAction = lighthub_ns.class_(
    "RequestCapabilitiesAction", automation.Action
)

NumericType = lighthub_ns.enum("NumericType")
VALUE_TYPES = {
    "auto": NumericType.VALUE_AUTO,
    "tens": NumericType.VALUE_TENS,
    "float": NumericType.VALUE_FLOAT,
    "celsius": NumericType.VALUE_CELSIUS,
    "fahrenheit": NumericType.VALUE_FAHRENHEIT,
    "int32": NumericType.VALUE_INT32,
    "uint32": NumericType.VALUE_UINT32,
    "percents255": NumericType.VALUE_PERCENTS255,
}
SCALAR_TYPES = tuple(key for key in VALUE_TYPES if key != "auto")
STORAGE_NAMES = ("void", "percents255", "hsv255", "hs", "rgb", "rgbw", "tens",
                 "float", "celsius", "fahrenheit", "int32", "uint32")


def validate_storage(value):
    if isinstance(value, str) and value.lower() in STORAGE_NAMES:
        return STORAGE_NAMES.index(value.lower())
    return cv.int_range(min=0, max=11)(value)

# Protocol 1.0 suffix codes (S_*). Higher numeric suffixes are allowed via ints.
SUFFIXES = {
    "none": 0,
    "cmd": 1,
    "set": 2,
    "val": 3,
    "del": 4,
    "hsv": 5,
    "rgb": 6,
    "fan": 7,
    "mode": 8,
    "ctrl": 9,
    "hue": 10,
    "sat": 11,
    "temp": 12,
    "raw": 13,
}

# Protocol 1.0 command codes (CMD_*).
COMMANDS = {
    "void": 0,
    "on": 1,
    "off": 2,
    "rest": 3,
    "toggle": 4,
    "halt": 5,
    "xon": 6,
    "xoff": 7,
    "increase": 8,
    "decrease": 9,
    "enable": 10,
    "disable": 11,
    "unfreeze": 12,
    "freeze": 13,
    "auto": 14,
    "fan_only": 15,
    "high": 16,
    "medium": 17,
    "low": 18,
    "heat_cool": 19,
    "heat": 20,
    "cool": 21,
    "dry": 22,
    "rgb": 23,
    "hsv": 24,
    "reset": 25,
}

CONF_SUFFIX_NAMES = "|".join(SUFFIXES)
CONF_COMMAND_NAMES = "|".join(COMMANDS)


def validate_suffix(value: object) -> int:
    if isinstance(value, bool):
        raise cv.Invalid("suffix must be a name or integer 0..255")
    if isinstance(value, int):
        return cv.int_range(min=0, max=255)(value)
    if isinstance(value, str):
        key = value.lower()
        if key in SUFFIXES:
            return SUFFIXES[key]
        try:
            return cv.int_range(min=0, max=255)(int(value, 0))
        except ValueError:
            pass
    raise cv.Invalid(f"suffix must be one of {CONF_SUFFIX_NAMES} or integer 0..255")


def validate_command(value: object) -> int:
    if isinstance(value, bool):
        raise cv.Invalid("command must be a name or integer 0..255")
    if isinstance(value, int):
        return cv.int_range(min=0, max=255)(value)
    if isinstance(value, str):
        key = value.lower()
        if key in COMMANDS:
            return COMMANDS[key]
        try:
            return cv.int_range(min=0, max=255)(int(value, 0))
        except ValueError:
            pass
    raise cv.Invalid(f"command must be one of {CONF_COMMAND_NAMES} or integer 0..255")


def _validate_number_bounds(config: ConfigType) -> ConfigType:
    if config[CONF_MAX_VALUE] <= config[CONF_MIN_VALUE]:
        raise cv.Invalid("max_value must be greater than min_value")
    return config


ITEM_COMMON_SCHEMA = cv.Schema(
    {
        cv.Required(CONF_LIGHTHUB_ID): cv.use_id(LighthubComponent),
        cv.Required(CONF_CONTROLLER_ID): cv.int_range(min=1, max=255),
        cv.Required(CONF_ITEM_ID): cv.int_range(min=1, max=1023),
        cv.Optional(CONF_SUBITEM, default=63): cv.int_range(min=0, max=63),
    }
)

STATUS_FILTER_SCHEMA = cv.Schema(
    {
        cv.Optional(CONF_SUFFIX): validate_suffix,
        cv.Optional("on_item_stale"): automation.validate_automation(),
    }
)


def validate_devices(config: ConfigType) -> ConfigType:
    ids = {config[CONF_CONTROLLER_ID]}
    macs = set()
    if CONF_DISCOVERY_MAC in config:
        mac = config[CONF_DISCOVERY_MAC]
        if not config[CONF_CONTROLLER_ID] or not any(mac.parts) or mac.parts[0] & 1:
            raise cv.Invalid("discovery_mac requires a unicast MAC and a nonzero controller_id")
        macs.add(str(mac))
    for device in config[CONF_DEVICES]:
        target = device[CONF_CONTROLLER_ID]
        if target in ids:
            raise cv.Invalid(f"Duplicate or local controller_id {target} in devices")
        ids.add(target)
        if not 0 < device[CONF_DEVICE_TIMEOUT].total_milliseconds <= 0x7FFFFFFF:
            raise cv.Invalid("device_timeout must be between 1s and 2147483s")
        if CONF_MAC in device:
            mac = str(device[CONF_MAC])
            if mac in macs or mac in ("00:00:00:00:00:00", "FF:FF:FF:FF:FF:FF"):
                raise cv.Invalid(f"Invalid or duplicate LightHub MAC {mac}")
            macs.add(mac)
    return config


DEVICE_SCHEMA = cv.Schema(
    {
        cv.Required(CONF_CONTROLLER_ID): cv.int_range(min=1, max=255),
        cv.Optional(CONF_MAC): cv.mac_address,
        cv.Optional(CONF_DEVICE_TIMEOUT, default="90s"): cv.positive_time_period_seconds,
    }
)

ID_LIST = cv.ensure_list(cv.int_range(min=1, max=255))
PEER_SCHEMA = cv.Schema(
    {
        cv.Required(CONF_PI): cv.use_id(packet_interface.PacketInterface),
        cv.Required(CONF_CONTROLLER_ID): cv.int_range(min=1, max=255),
        cv.Optional("lookup_mac"): cv.mac_address,
        cv.Optional("targets", default=[]): ID_LIST,
        cv.Optional("subscriptions", default=[]): ID_LIST,
        cv.Optional("allow_downlink", default=False): cv.boolean,
        cv.Optional("publish_to_can", default=False): cv.boolean,
    }
)


def validate_routes(config):
    peers = config[CONF_PEERS]
    bridge = CONF_CANBUS_ID in config
    own = config[CONF_CONTROLLER_ID]
    if not bridge and len(peers) != 1:
        raise cv.Invalid("Without canbus_id configure one radio_peers uplink")
    if not peers:
        if "on_radio_connected" in config or "on_radio_disconnected" in config:
            raise cv.Invalid("Radio session callbacks require radio_peers")
        return config
    if not own:
        raise cv.Invalid("Radio requires a nonzero controller_id")
    remote = {p[CONF_CONTROLLER_ID] for p in peers}
    if len(remote) != len(peers) or own in remote:
        raise cv.Invalid("Each radio peer needs a unique non-local controller_id")
    configured = {d[CONF_CONTROLLER_ID]: d for d in config[CONF_DEVICES]}
    if not bridge and any(CONF_MAC in d for d in configured.values()):
        raise cv.Invalid("Pin CAN source MACs on the gateway; endpoints receive only subscribed reports")
    macs = {str(d[CONF_MAC]) for d in configured.values() if CONF_MAC in d}
    macs.add(str(config.get(CONF_DISCOVERY_MAC)))
    for peer in peers:
        address = peer[CONF_CONTROLLER_ID]
        routes = set(peer["targets"] + peer["subscriptions"])
        if routes & (remote if bridge else {own}):
            raise cv.Invalid("Radio routes cannot reflect traffic or connect two endpoints")
        if not bridge and ("lookup_mac" in peer or peer["publish_to_can"]):
            raise cv.Invalid("lookup_mac and publish_to_can belong on the CAN gateway")
        if bridge and CONF_MAC in configured.get(address, {}):
            raise cv.Invalid("Use lookup_mac on the radio peer, not a passive CAN MAC pin")
        if "lookup_mac" in peer:
            mac = peer["lookup_mac"]
            if not any(mac.parts) or mac.parts[0] & 1 or str(mac) in macs:
                raise cv.Invalid("Invalid or duplicate logical lookup_mac")
            macs.add(str(mac))
        # Track maintenance and freshness even for routes without an entity.
        for target in sorted((routes | {address}) - {own}):
            if target not in configured:
                device = DEVICE_SCHEMA({CONF_CONTROLLER_ID: target})
                configured[target] = device
                config[CONF_DEVICES].append(device)
    return config


def final_validate(config):
    peers = config[CONF_PEERS]
    if not peers:
        return config
    radio = fv.full_config.get().get("espnow", {})
    if radio.get("auto_add_peer", True):
        raise cv.Invalid("Set espnow.auto_add_peer: false for LightHub")
    addresses, keys = set(), set()
    for peer in peers:
        link = packet_interface.interface_layers(peer[CONF_PI])
        mac = str(link.get("peer_address"))
        security = link.get("encryption", {})
        reliability = link.get("reliability", {})
        if (link.get("platform") != "espnow" or mac in ("None", "FF:FF:FF:FF:FF:FF")
                or "addressing" in link or "fragmentation" in link or "compression" in link
                or not isinstance(security, dict) or not security.get("rolling_code_enable")
                or security.get("type") != "xxtea" or not isinstance(reliability, dict)
                or reliability.get("type") != "hdlc" or "session" not in link):
            raise cv.Invalid("Use unicast ESP-NOW PI with XXTEA, rolling code, HDLC and session")
        if mac in addresses or security["key"] in keys:
            raise cv.Invalid("Use a different radio MAC and key for every peer")
        addresses.add(mac)
        keys.add(security["key"])
    return config


FINAL_VALIDATE_SCHEMA = final_validate

LOCAL_ITEM_SCHEMA = cv.All(
    cv.Schema(
        {
            cv.Required(CONF_ITEM_ID): cv.int_range(min=1, max=1023),
            cv.Optional(CONF_LIGHT_ID): cv.use_id(light.LightState),
            cv.Optional("rgbw"): cv.boolean,
            cv.Optional(CONF_SENSOR_ID): cv.use_id(sensor.Sensor),
            cv.Optional("binary_sensor_id"): cv.use_id(binary_sensor.BinarySensor),
            cv.Optional("switch_id"): cv.use_id(switch.Switch),
            cv.Optional("number_id"): cv.use_id(number.Number),
            cv.Optional("on_command"): automation.validate_automation(),
            cv.Optional(CONF_VALUE_TYPE): cv.one_of(*SCALAR_TYPES, lower=True),
        }
    ),
    cv.has_exactly_one_key(CONF_LIGHT_ID, CONF_SENSOR_ID, "binary_sensor_id", "switch_id", "number_id", "on_command"),
)


def validate_local_items(config: ConfigType) -> ConfigType:
    if config[CONF_LOCAL_ITEMS] and config[CONF_CONTROLLER_ID] == 0:
        raise cv.Invalid("local_items require a nonzero local controller_id")
    ids = set()
    for item in config[CONF_LOCAL_ITEMS]:
        if "rgbw" in item and CONF_LIGHT_ID not in item:
            raise cv.Invalid("rgbw requires light_id with RGB + white output")
        if CONF_VALUE_TYPE in item and CONF_SENSOR_ID not in item and "number_id" not in item:
            raise cv.Invalid("local_items value_type requires sensor_id or number_id")
        if "number_id" in item and CONF_VALUE_TYPE not in item:
            raise cv.Invalid("local number_id requires an explicit value_type")
        if item[CONF_ITEM_ID] in ids:
            raise cv.Invalid(f"Duplicate local item_id {item[CONF_ITEM_ID]}")
        ids.add(item[CONF_ITEM_ID])
    return config

CONFIG_SCHEMA = cv.All(
    cv.Schema(
        {
            cv.GenerateID(): cv.declare_id(LighthubComponent),
            cv.Optional(CONF_CANBUS_ID): cv.use_id(CanbusComponent),
            cv.Optional(CONF_PEERS, default=[]): cv.All(cv.ensure_list(PEER_SCHEMA), cv.Length(max=8)),
            cv.Optional(CONF_DEVICES, default=[]): cv.ensure_list(DEVICE_SCHEMA),
            cv.Optional(CONF_LOCAL_ITEMS, default=[]): cv.ensure_list(LOCAL_ITEM_SCHEMA),
            cv.Optional(CONF_CONTROLLER_ID, default=0): cv.int_range(min=0, max=255),
            cv.Optional(CONF_DISCOVERY_MAC): cv.mac_address,
            cv.Optional(CONF_STATUS_TIMEOUT, default="120s"): cv.positive_time_period_milliseconds,
            cv.Optional(CONF_HEARTBEAT_INTERVAL, default="30s"): cv.positive_time_period_milliseconds,
            **{cv.Optional(key): automation.validate_automation() for key in MESSAGE_EVENTS},
            cv.Optional("on_command_failed"): automation.validate_automation(),
            **{cv.Optional(key): automation.validate_automation() for key in DEVICE_EVENTS},
        }
    ).extend(cv.COMPONENT_SCHEMA),
    validate_devices,
    validate_local_items,
    validate_routes,
)


async def setup_lighthub_item(var: MockObj, config: ConfigType) -> None:
    await setup_lighthub_target(var, config)
    if config.get(CONF_REQUIRE_FRESH_STATUS):
        cg.add(var.set_require_fresh_status(True))
    if CONF_SUFFIX in config:
        cg.add(var.set_suffix_filter(True, config[CONF_SUFFIX]))
    else:
        cg.add(var.set_suffix_filter(False, 0))
    cg.add(var.setup_binding())
    for conf in config.get("on_item_stale", []):
        await automation.build_callback_automation(var, "add_stale_callback", [], conf)


async def setup_lighthub_target(var: MockObj, config: ConfigType) -> None:
    parent = await cg.get_variable(config[CONF_LIGHTHUB_ID])
    cg.add(var.set_parent(parent))
    cg.add(var.set_controller_id(config[CONF_CONTROLLER_ID]))
    cg.add(var.set_item_id(config[CONF_ITEM_ID]))
    cg.add(var.set_subitem(config[CONF_SUBITEM]))


REQUEST_CAPABILITIES_ACTION_SCHEMA = cv.Schema(
    {
        cv.GenerateID(CONF_LIGHTHUB_ID): cv.use_id(LighthubComponent),
        cv.Required(CONF_CONTROLLER_ID): cv.templatable(cv.int_range(min=1, max=255)),
    }
)

automation.register_apply_condition(
    "lighthub.item_available",
    cv.maybe_simple_value({cv.Required(CONF_ID): cv.use_id(LighthubItemListener)}, key=CONF_ID),
    "has_fresh_status()",
)

for check in ("device_online", "device_in_app", "route_available"):
    automation.register_apply_condition(
        f"lighthub.{check}",
        REQUEST_CAPABILITIES_ACTION_SCHEMA,
        automation.ApplyCall(check + "({})", ((CONF_CONTROLLER_ID, cg.uint32),)),
        id_key=CONF_LIGHTHUB_ID,
    )

automation.register_apply_condition(
    "lighthub.has_capability",
    REQUEST_CAPABILITIES_ACTION_SCHEMA.extend({cv.Required("mask"): cv.uint32_t}),
    automation.ApplyCall("has_capability({}, {})", ((CONF_CONTROLLER_ID, cg.uint32), ("mask", cg.uint32))),
    id_key=CONF_LIGHTHUB_ID,
)

automation.register_apply_action(
    "lighthub.refresh",
    REQUEST_CAPABILITIES_ACTION_SCHEMA.extend(
        {
            cv.Required(CONF_ITEM_ID): cv.templatable(cv.int_range(min=1, max=1023)),
            cv.Optional(CONF_SUFFIX, default=0): cv.All(validate_suffix, cv.int_range(min=0, max=2)),
        }
    ),
    automation.ApplyCall("refresh({}, {}, {})", (
        (CONF_CONTROLLER_ID, cg.uint32), (CONF_ITEM_ID, cg.uint32), (CONF_SUFFIX, cg.uint32)
    )),
    id_key=CONF_LIGHTHUB_ID,
)

ITEM_ACTION_SCHEMA = REQUEST_CAPABILITIES_ACTION_SCHEMA.extend(
    {
        cv.Required(CONF_ITEM_ID): cv.templatable(cv.int_range(min=1, max=1023)),
        cv.Optional(CONF_SUBITEM, default=63): cv.templatable(
            cv.int_range(min=0, max=63)
        ),
    }
)


async def setup_action(var, config, args):
    cg.add(var.set_parent(await cg.get_variable(config[CONF_LIGHTHUB_ID])))
    cg.add(var.set_controller_id(await cg.templatable(config[CONF_CONTROLLER_ID], args, cg.uint32)))
    if CONF_ITEM_ID in config:
        cg.add(var.set_item_id(await cg.templatable(config[CONF_ITEM_ID], args, cg.uint32)))
        cg.add(var.set_subitem(await cg.templatable(config[CONF_SUBITEM], args, cg.uint32)))
        cg.add(var.set_suffix(await cg.templatable(config[CONF_SUFFIX], args, cg.uint32)))


PAYLOAD_FIELDS = {
    cv.Required(CONF_COMMAND): cv.templatable(validate_command),
    cv.Optional("arg_type", default=0): cv.templatable(validate_storage),
    cv.Optional("cmd_effect", default=0): cv.int_range(min=0, max=15),
    cv.Optional("cmd_param", default=0): cv.uint8_t,
    cv.Optional("parameter", default=0): cv.templatable(cv.uint32_t),
}
SEND_COMMAND_ACTION_SCHEMA = ITEM_ACTION_SCHEMA.extend(
    {**PAYLOAD_FIELDS, cv.Optional(CONF_SUFFIX, default="cmd"): cv.templatable(validate_suffix)}
)

automation.register_apply_action(
    "lighthub.report_status",
    cv.Schema({
        **PAYLOAD_FIELDS,
        cv.GenerateID(CONF_LIGHTHUB_ID): cv.use_id(LighthubComponent),
        cv.Required(CONF_ITEM_ID): cv.int_range(min=1, max=1023),
        cv.Optional(CONF_SUFFIX, default="none"): cv.templatable(validate_suffix),
    }),
    automation.ApplyCall("report_status({}, {}, {}, {}, {}, {}, {})", (
        (CONF_ITEM_ID, cg.uint32), (CONF_SUFFIX, cg.uint32), (CONF_COMMAND, cg.uint32),
        ("arg_type", cg.uint32), ("parameter", cg.uint32), ("cmd_effect", cg.uint8), ("cmd_param", cg.uint8),
    )),
    id_key=CONF_LIGHTHUB_ID,
)


@automation.register_action(
    "lighthub.send_command",
    SendCommandAction,
    SEND_COMMAND_ACTION_SCHEMA,
    synchronous=True,
)
async def lighthub_send_command_to_code(config, action_id, template_arg, args):
    var = cg.new_Pvariable(action_id, template_arg)
    await setup_action(var, config, args)
    cg.add(var.set_command(await cg.templatable(config[CONF_COMMAND], args, cg.uint32)))
    cg.add(var.set_arg_type(await cg.templatable(config["arg_type"], args, cg.uint32)))
    cg.add(var.set_parameter(await cg.templatable(config["parameter"], args, cg.uint32)))
    cg.add(var.set_extensions(config["cmd_effect"], config["cmd_param"]))
    return var


SET_VALUE_ACTION_SCHEMA = ITEM_ACTION_SCHEMA.extend(
    {
        cv.Optional(CONF_SUFFIX, default="set"): cv.templatable(validate_suffix),
        cv.Required(CONF_VALUE_TYPE): cv.one_of(
            *(key for key in VALUE_TYPES if key != "auto"), lower=True
        ),
        cv.Required("value"): cv.templatable(cv.float_),
    }
)


@automation.register_action(
    "lighthub.set_value",
    SetValueAction,
    SET_VALUE_ACTION_SCHEMA,
    synchronous=True,
)
async def lighthub_set_value_to_code(config, action_id, template_arg, args):
    var = cg.new_Pvariable(action_id, template_arg)
    await setup_action(var, config, args)
    cg.add(var.set_value_type(VALUE_TYPES[config[CONF_VALUE_TYPE]]))
    cg.add(
        var.set_value(await cg.templatable(config["value"], args, cg.float_))
    )
    return var


REQUEST_STATUS_ACTION_SCHEMA = ITEM_ACTION_SCHEMA.extend(
    {
        cv.Optional(CONF_SUFFIX, default=0): cv.templatable(validate_suffix),
    }
)


@automation.register_action(
    "lighthub.request_status",
    RequestStatusAction,
    REQUEST_STATUS_ACTION_SCHEMA,
    synchronous=True,
)
async def lighthub_request_status_to_code(config, action_id, template_arg, args):
    var = cg.new_Pvariable(action_id, template_arg)
    await setup_action(var, config, args)
    return var


@automation.register_action(
    "lighthub.request_capabilities",
    RequestCapabilitiesAction,
    REQUEST_CAPABILITIES_ACTION_SCHEMA,
    synchronous=True,
)
async def lighthub_request_capabilities_to_code(
    config, action_id, template_arg, args
):
    var = cg.new_Pvariable(action_id, template_arg)
    await setup_action(var, config, args)
    return var


async def to_code(config: ConfigType) -> None:
    var = cg.new_Pvariable(config[CONF_ID])
    await cg.register_component(var, config)
    if CONF_CANBUS_ID in config:
        bus = await cg.get_variable(config[CONF_CANBUS_ID])
        cg.add(var.set_canbus(bus))
    else:
        cg.add_define("LIGHTHUB_RADIO_ONLY")
    if config[CONF_PEERS]:
        cg.add_define("USE_LIGHTHUB_RADIO")
    for peer in config[CONF_PEERS]:
        if packet_interface.interface_packet_size(peer[CONF_PI]) < 18:
            raise cv.Invalid("LightHub requires room for an 18-byte envelope")
        link = await cg.get_variable(peer[CONF_PI])
        mac = peer["lookup_mac"].as_hex if "lookup_mac" in peer else 0
        cg.add(var.add_radio_peer(link, peer[CONF_CONTROLLER_ID], mac,
                                  cg.ArrayInitializer(*peer["targets"]),
                                  cg.ArrayInitializer(*peer["subscriptions"]),
                                  peer["allow_downlink"], peer["publish_to_can"]))
    cg.add(var.set_controller_id(config[CONF_CONTROLLER_ID]))
    if CONF_DISCOVERY_MAC in config:
        cg.add(var.set_discovery_mac(config[CONF_DISCOVERY_MAC].as_hex))
    cg.add(var.set_status_timeout_ms(config[CONF_STATUS_TIMEOUT].total_milliseconds))
    cg.add(var.set_heartbeat_interval_ms(config[CONF_HEARTBEAT_INTERVAL].total_milliseconds))
    for device in config[CONF_DEVICES]:
        mac = device[CONF_MAC].as_hex if CONF_MAC in device else 0
        cg.add(var.monitor_device(device[CONF_CONTROLLER_ID], mac, device[CONF_DEVICE_TIMEOUT].total_milliseconds))
    for item in config[CONF_LOCAL_ITEMS]:
        item_id = item[CONF_ITEM_ID]
        value_type = VALUE_TYPES[item.get(CONF_VALUE_TYPE, "float")]
        if CONF_SENSOR_ID in item:
            source = await cg.get_variable(item[CONF_SENSOR_ID])
            cg.add(var.register_local_sensor(item_id, source, value_type))
        elif "number_id" in item:
            cg.add(var.register_local_number(item_id, await cg.get_variable(item["number_id"]), value_type))
        elif "switch_id" in item:
            cg.add(var.register_local_switch(item_id, await cg.get_variable(item["switch_id"])))
        elif "binary_sensor_id" in item:
            cg.add(var.register_local_binary(item_id, await cg.get_variable(item["binary_sensor_id"])))
        elif "on_command" in item:
            cg.add(var.register_command_item(item_id))
            for conf in item["on_command"]:
                await automation.build_callback_automation(
                    var, "add_local_command_callback", [(ItemCommandPayload, "x")], conf,
                    params=[(cg.uint16, "item_id"), (ItemCommandPayload, "x")],
                    forward=["x"], when=f"item_id == {item_id}",
                )
        else:
            light_var = await cg.get_variable(item[CONF_LIGHT_ID])
            cg.add(var.register_local_rgb(item_id, light_var, item.get("rgbw", False)))
    for key, event in DEVICE_EVENTS.items():
        for conf in config.get(key, []):
            await automation.build_callback_automation(
                var, "add_device_callback", [(cg.uint8, "controller_id")], conf,
                params=[(DeviceEvent, "event"), (cg.uint8, "controller_id")],
                forward=["controller_id"],
                when=f"event == esphome::lighthub::DeviceEvent::{event}",
            )
    for key, (callback, message) in MESSAGE_EVENTS.items():
        for conf in config.get(key, []):
            await automation.build_callback_automation(var, callback, [(message, "x")], conf)
    for conf in config.get("on_command_failed", []):
        await automation.build_callback_automation(
            var, "add_command_failed_callback", [(cg.uint32, "controller_id"), (cg.uint32, "item_id")], conf
        )

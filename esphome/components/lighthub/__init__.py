"""LightHub protocol 1.1 external component for ESPHome.

Initial scope: CAN-only command/status, explicit item entities and
capability-gated status queries. Legacy config streaming and radio
transport are intentionally not implemented in this stage.
"""

from __future__ import annotations

from esphome import automation
import esphome.codegen as cg
from esphome.components.canbus import CanbusComponent
import esphome.config_validation as cv
from esphome.const import CONF_ID, CONF_MAX_VALUE, CONF_MIN_VALUE
from esphome.components import light, sensor
from esphome.cpp_generator import MockObj
from esphome.types import ConfigType

DOMAIN = "lighthub"
DEPENDENCIES = ["canbus"]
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
DeviceEvent = lighthub_ns.enum("DeviceEvent", is_class=True)
DEVICE_EVENTS = {
    "on_device_online": "ONLINE",
    "on_device_offline": "OFFLINE",
    "on_device_restart": "RESTART",
    "on_device_mode_change": "MODE_CHANGE",
    "on_device_conflict": "CONFLICT",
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
    "int32": NumericType.VALUE_INT32,
    "uint32": NumericType.VALUE_UINT32,
    "percents255": NumericType.VALUE_PERCENTS255,
}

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

LOCAL_ITEM_SCHEMA = cv.All(
    cv.Schema(
        {
            cv.Required(CONF_ITEM_ID): cv.int_range(min=1, max=1023),
            cv.Optional(CONF_LIGHT_ID): cv.use_id(light.LightState),
            cv.Optional(CONF_SENSOR_ID): cv.use_id(sensor.Sensor),
            cv.Optional(CONF_VALUE_TYPE): cv.one_of("float", "celsius", lower=True),
        }
    ),
    cv.has_exactly_one_key(CONF_LIGHT_ID, CONF_SENSOR_ID),
)


def validate_local_items(config: ConfigType) -> ConfigType:
    if config[CONF_LOCAL_ITEMS] and config[CONF_CONTROLLER_ID] == 0:
        raise cv.Invalid("local_items require a nonzero local controller_id")
    ids = set()
    for item in config[CONF_LOCAL_ITEMS]:
        if CONF_LIGHT_ID in item and CONF_VALUE_TYPE in item:
            raise cv.Invalid("local_items value_type requires sensor_id")
        if item[CONF_ITEM_ID] in ids:
            raise cv.Invalid(f"Duplicate local item_id {item[CONF_ITEM_ID]}")
        ids.add(item[CONF_ITEM_ID])
    return config

CONFIG_SCHEMA = cv.All(
    cv.Schema(
        {
            cv.GenerateID(): cv.declare_id(LighthubComponent),
            cv.Required(CONF_CANBUS_ID): cv.use_id(CanbusComponent),
            cv.Optional(CONF_DEVICES, default=[]): cv.ensure_list(DEVICE_SCHEMA),
            cv.Optional(CONF_LOCAL_ITEMS, default=[]): cv.ensure_list(LOCAL_ITEM_SCHEMA),
            cv.Optional(CONF_CONTROLLER_ID, default=0): cv.int_range(min=0, max=255),
            cv.Optional(CONF_STATUS_TIMEOUT, default="120s"): cv.positive_time_period_milliseconds,
            cv.Optional(CONF_HEARTBEAT_INTERVAL, default="30s"): cv.positive_time_period_milliseconds,
            cv.Optional("on_item_status"): automation.validate_automation(),
            cv.Optional("on_command_failed"): automation.validate_automation(),
            **{cv.Optional(key): automation.validate_automation() for key in DEVICE_EVENTS},
        }
    ).extend(cv.COMPONENT_SCHEMA),
    validate_devices,
    validate_local_items,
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


SEND_COMMAND_ACTION_SCHEMA = ITEM_ACTION_SCHEMA.extend(
    {
        cv.Required(CONF_COMMAND): cv.templatable(validate_command),
        cv.Optional(CONF_SUFFIX, default="cmd"): cv.templatable(validate_suffix),
        cv.Optional("arg_type", default=0): cv.templatable(cv.int_range(min=0, max=11)),
        cv.Optional("parameter", default=0): cv.templatable(cv.uint32_t),
    }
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
    bus = await cg.get_variable(config[CONF_CANBUS_ID])
    cg.add(var.set_canbus(bus))
    cg.add(var.set_controller_id(config[CONF_CONTROLLER_ID]))
    cg.add(var.set_status_timeout_ms(config[CONF_STATUS_TIMEOUT].total_milliseconds))
    cg.add(var.set_heartbeat_interval_ms(config[CONF_HEARTBEAT_INTERVAL].total_milliseconds))
    for device in config[CONF_DEVICES]:
        mac = device[CONF_MAC].as_hex if CONF_MAC in device else 0
        cg.add(var.monitor_device(device[CONF_CONTROLLER_ID], mac, device[CONF_DEVICE_TIMEOUT].total_milliseconds))
    for item in config[CONF_LOCAL_ITEMS]:
        if CONF_SENSOR_ID in item:
            source = await cg.get_variable(item[CONF_SENSOR_ID])
            cg.add(var.register_local_sensor(item[CONF_ITEM_ID], source, item.get(CONF_VALUE_TYPE) == "celsius"))
        else:
            light_var = await cg.get_variable(item[CONF_LIGHT_ID])
            cg.add(var.register_local_rgb(item[CONF_ITEM_ID], light_var))
    for key, event in DEVICE_EVENTS.items():
        for conf in config.get(key, []):
            await automation.build_callback_automation(
                var, "add_device_callback", [(cg.uint8, "controller_id")], conf,
                params=[(DeviceEvent, "event"), (cg.uint8, "controller_id")],
                forward=["controller_id"],
                when=f"event == esphome::lighthub::DeviceEvent::{event}",
            )
    for conf in config.get("on_item_status", []):
        await automation.build_callback_automation(var, "add_status_callback", [(StatusEvent, "x")], conf)
    for conf in config.get("on_command_failed", []):
        await automation.build_callback_automation(
            var, "add_command_failed_callback", [(cg.uint32, "controller_id"), (cg.uint32, "item_id")], conf
        )

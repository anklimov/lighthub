import esphome.codegen as cg
from esphome.components import light
import esphome.config_validation as cv
from esphome.const import CONF_GAMMA_CORRECT, CONF_OUTPUT_ID
from esphome.types import ConfigType

from . import (
    CONF_REQUIRE_FRESH_STATUS,
    CONF_SEND_SUFFIX,
    ITEM_COMMON_SCHEMA,
    LighthubItemListener,
    STATUS_FILTER_SCHEMA,
    lighthub_ns,
    setup_lighthub_item,
    validate_suffix,
)

LighthubLight = lighthub_ns.class_(
    "LighthubLight", light.LightOutput, cg.Component, LighthubItemListener
)

CONFIG_SCHEMA = (
    light.RGB_LIGHT_SCHEMA.extend(
        {
            cv.GenerateID(CONF_OUTPUT_ID): cv.declare_id(LighthubLight),
            # Protocol values are raw 0..255 RGB; no local LED gamma is assumed.
            cv.Optional(CONF_GAMMA_CORRECT, default=1.0): cv.positive_float,
            cv.Optional("rgbw", default=False): cv.boolean,
        }
    )
    .extend(ITEM_COMMON_SCHEMA)
    .extend(STATUS_FILTER_SCHEMA)
    .extend(
        {
            cv.Optional(CONF_SEND_SUFFIX, default="rgb"): validate_suffix,
            cv.Optional(CONF_REQUIRE_FRESH_STATUS, default=False): cv.boolean,
        }
    )
)


async def to_code(config: ConfigType) -> None:
    var = cg.new_Pvariable(config[CONF_OUTPUT_ID])
    cg.add(var.set_rgbw(config["rgbw"]))
    await light.register_light(var, config)
    await cg.register_component(var, config)
    await setup_lighthub_item(var, config)
    cg.add(var.set_send_suffix(config[CONF_SEND_SUFFIX]))

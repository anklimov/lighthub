import esphome.codegen as cg
from esphome.components import binary_sensor
import esphome.config_validation as cv
from esphome.types import ConfigType

from . import (
    CONF_VALUE_TYPE,
    ITEM_COMMON_SCHEMA,
    LighthubItemListener,
    STATUS_FILTER_SCHEMA,
    VALUE_TYPES,
    lighthub_ns,
    setup_lighthub_item,
)

LighthubBinarySensor = lighthub_ns.class_(
    "LighthubBinarySensor", binary_sensor.BinarySensor, LighthubItemListener
)

CONFIG_SCHEMA = (
    binary_sensor.binary_sensor_schema(LighthubBinarySensor)
    .extend(ITEM_COMMON_SCHEMA)
    .extend(STATUS_FILTER_SCHEMA)
    .extend(
        {
            cv.Optional(CONF_VALUE_TYPE, default="auto"): cv.one_of(
                *VALUE_TYPES, lower=True
            ),
        }
    )
)


async def to_code(config: ConfigType) -> None:
    var = await binary_sensor.new_binary_sensor(config)
    await setup_lighthub_item(var, config)
    cg.add(var.set_value_type(VALUE_TYPES[config[CONF_VALUE_TYPE]]))

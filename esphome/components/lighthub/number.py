import esphome.codegen as cg
from esphome.components import number
import esphome.config_validation as cv
from esphome.const import CONF_MAX_VALUE, CONF_MIN_VALUE, CONF_STEP
from esphome.types import ConfigType

from . import (
    CONF_REQUIRE_FRESH_STATUS,
    CONF_SEND_SUFFIX,
    CONF_VALUE_TYPE,
    ITEM_COMMON_SCHEMA,
    LighthubItemListener,
    STATUS_FILTER_SCHEMA,
    VALUE_TYPES,
    _validate_number_bounds,
    lighthub_ns,
    setup_lighthub_item,
    validate_suffix,
)

LighthubNumber = lighthub_ns.class_("LighthubNumber", number.Number, LighthubItemListener)

NUMERIC_VALUE_TYPES = {key for key in VALUE_TYPES if key != "auto"}

CONFIG_SCHEMA = cv.All(
    number.number_schema(LighthubNumber)
    .extend(ITEM_COMMON_SCHEMA)
    .extend(STATUS_FILTER_SCHEMA)
    .extend(
        {
            cv.Required(CONF_VALUE_TYPE): cv.one_of(
                *NUMERIC_VALUE_TYPES, lower=True
            ),
            cv.Optional(CONF_SEND_SUFFIX, default="set"): validate_suffix,
            cv.Optional(CONF_REQUIRE_FRESH_STATUS, default=False): cv.boolean,
            cv.Required(CONF_MIN_VALUE): cv.float_,
            cv.Required(CONF_MAX_VALUE): cv.float_,
            cv.Required(CONF_STEP): cv.positive_float,
        }
    ),
    _validate_number_bounds,
)


async def to_code(config: ConfigType) -> None:
    var = await number.new_number(
        config,
        min_value=config[CONF_MIN_VALUE],
        max_value=config[CONF_MAX_VALUE],
        step=config[CONF_STEP],
    )
    await setup_lighthub_item(var, config)
    cg.add(var.set_value_type(VALUE_TYPES[config[CONF_VALUE_TYPE]]))
    cg.add(var.set_send_suffix(config[CONF_SEND_SUFFIX]))

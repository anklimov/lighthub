import esphome.codegen as cg
from esphome.components import switch
import esphome.config_validation as cv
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

LighthubSwitch = lighthub_ns.class_("LighthubSwitch", switch.Switch, LighthubItemListener)

CONFIG_SCHEMA = (
    switch.switch_schema(
        LighthubSwitch,
        block_inverted=True,
        default_restore_mode="DISABLED",
    )
    .extend(ITEM_COMMON_SCHEMA)
    .extend(STATUS_FILTER_SCHEMA)
    .extend(
        {
            cv.Optional(CONF_SEND_SUFFIX, default="cmd"): validate_suffix,
            cv.Optional(CONF_REQUIRE_FRESH_STATUS, default=False): cv.boolean,
        }
    )
)


async def to_code(config: ConfigType) -> None:
    var = await switch.new_switch(config)
    await setup_lighthub_item(var, config)
    cg.add(var.set_send_suffix(config[CONF_SEND_SUFFIX]))

import esphome.codegen as cg
from esphome.components import button
import esphome.config_validation as cv
from esphome.types import ConfigType

from . import (
    CONF_COMMAND,
    CONF_SEND_SUFFIX,
    ITEM_COMMON_SCHEMA,
    lighthub_ns,
    setup_lighthub_target,
    validate_command,
    validate_suffix,
)

LighthubButton = lighthub_ns.class_("LighthubButton", button.Button)

CONFIG_SCHEMA = (
    button.button_schema(LighthubButton)
    .extend(ITEM_COMMON_SCHEMA)
    .extend(
        {
            cv.Optional(CONF_COMMAND, default="toggle"): validate_command,
            cv.Optional(CONF_SEND_SUFFIX, default="cmd"): validate_suffix,
        }
    )
)


async def to_code(config: ConfigType) -> None:
    var = await button.new_button(config)
    await setup_lighthub_target(var, config)
    cg.add(var.set_command(config[CONF_COMMAND]))
    cg.add(var.set_send_suffix(config[CONF_SEND_SUFFIX]))

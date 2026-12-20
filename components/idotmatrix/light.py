import esphome.codegen as cg
import esphome.config_validation as cv
from esphome.components import light

from . import CONF_IDOTMATRIX, IDotMatrix

CODEOWNERS = ["@tilllt"]
DEPENDENCIES = ["idotmatrix"]

# Farbe des Lauftexts (RGB) und Helligkeit des Displays
CONFIG_SCHEMA = light.RGB_LIGHT_SCHEMA.extend(
    {
        cv.GenerateID(CONF_IDOTMATRIX): cv.use_id(IDotMatrix),
    }
)


async def to_code(config):
    parent = await cg.get_variable(config[CONF_IDOTMATRIX])
    await light.register_light(parent, config)

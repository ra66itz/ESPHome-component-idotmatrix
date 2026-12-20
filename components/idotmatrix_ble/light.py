import esphome.codegen as cg
import esphome.config_validation as cv
from esphome.components import light

from . import CONF_IDOTMATRIX_BLE, IDotMatrixBLE

CODEOWNERS = ["@tilllt"]
DEPENDENCIES = ["idotmatrix_ble"]

# Farbe des Lauftexts (RGB) und Helligkeit des Displays
CONFIG_SCHEMA = light.RGB_LIGHT_SCHEMA.extend(
    {
        cv.GenerateID(CONF_IDOTMATRIX_BLE): cv.use_id(IDotMatrixBLE),
    }
)


async def to_code(config):
    parent = await cg.get_variable(config[CONF_IDOTMATRIX_BLE])
    await light.register_light(parent, config)

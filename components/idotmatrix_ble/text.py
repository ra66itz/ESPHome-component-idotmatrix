import esphome.codegen as cg
import esphome.config_validation as cv
from esphome.components import text

from . import CONF_IDOTMATRIX_BLE, IDotMatrixBLE, idotmatrix_ble_ns

CODEOWNERS = ["@tilllt"]
DEPENDENCIES = ["idotmatrix_ble"]

ShowText = idotmatrix_ble_ns.class_("ShowText", text.Text)

CONFIG_SCHEMA = text.text_schema(ShowText, mode="text", icon="mdi:message-text").extend(
    {
        cv.GenerateID(CONF_IDOTMATRIX_BLE): cv.use_id(IDotMatrixBLE),
        cv.Optional("max_length", default=200): cv.int_range(1, 255),
    }
)


async def to_code(config):
    parent = await cg.get_variable(config[CONF_IDOTMATRIX_BLE])
    var = await text.new_text(config, max_length=config["max_length"])
    await cg.register_parented(var, parent)

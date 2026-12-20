import esphome.codegen as cg
import esphome.config_validation as cv
from esphome.components import ble_client, light
from esphome.const import CONF_ID

CODEOWNERS = ["@tilllt"]
DEPENDENCIES = ["ble_client"]
AUTO_LOAD = ["light", "number", "switch", "text"]

CONF_IDOTMATRIX_BLE = "idotmatrix_ble"
CONF_TEXT_CELL = "text_cell"
CONF_TEXT_SPEED = "text_speed"
CONF_TEXT_MODE = "text_mode"
CONF_TEXT_COLOR_MODE = "text_color_mode"

idotmatrix_ble_ns = cg.esphome_ns.namespace("idotmatrix_ble")
IDotMatrixBLE = idotmatrix_ble_ns.class_(
    "IDotMatrixBLE", cg.Component, ble_client.BLEClientNode, light.LightOutput
)

CONFIG_SCHEMA = (
    cv.Schema(
        {
            cv.GenerateID(): cv.declare_id(IDotMatrixBLE),
            # 16 = kompakte 8x16-Zelle, 32 = große 16x32-Zelle (Pixel verdoppelt)
            cv.Optional(CONF_TEXT_CELL, default=16): cv.one_of(16, 32, int=True),
            cv.Optional(CONF_TEXT_SPEED, default=80): cv.int_range(0, 100),
            cv.Optional(CONF_TEXT_MODE, default=1): cv.int_range(0, 8),
            cv.Optional(CONF_TEXT_COLOR_MODE, default=0): cv.int_range(0, 5),
        }
    )
    .extend(cv.COMPONENT_SCHEMA)
    .extend(ble_client.BLE_CLIENT_SCHEMA)
)


async def to_code(config):
    var = cg.new_Pvariable(config[CONF_ID])
    await cg.register_component(var, config)
    await ble_client.register_ble_node(var, config)
    cg.add(var.set_text_cell(config[CONF_TEXT_CELL]))
    cg.add(var.set_text_speed(config[CONF_TEXT_SPEED]))
    cg.add(var.set_text_mode(config[CONF_TEXT_MODE]))
    cg.add(var.set_text_color_mode(config[CONF_TEXT_COLOR_MODE]))

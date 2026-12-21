import esphome.codegen as cg
import esphome.config_validation as cv
from esphome.components import ble_client, light, web_server_base
from esphome.components.web_server_base import CONF_WEB_SERVER_BASE_ID
from esphome.const import CONF_ID

CODEOWNERS = ["@tilllt"]
DEPENDENCIES = ["ble_client"]
AUTO_LOAD = ["light", "number", "select", "switch", "text", "web_server_base"]

CONF_IDOTMATRIX = "idotmatrix"
CONF_TEXT_CELL = "text_cell"
CONF_TEXT_SPEED = "text_speed"
CONF_TEXT_MODE = "text_mode"
CONF_TEXT_COLOR_MODE = "text_color_mode"
CONF_RENDER_MODE = "render_mode"

idotmatrix_ns = cg.esphome_ns.namespace("idotmatrix")
IDotMatrix = idotmatrix_ns.class_(
    "IDotMatrix", cg.Component, ble_client.BLEClientNode, light.LightOutput
)

CONFIG_SCHEMA = (
    cv.Schema(
        {
            cv.GenerateID(): cv.declare_id(IDotMatrix),
            # 16 = kompakte 8x16-Zelle, 32 = große 16x32-Zelle (Pixel verdoppelt)
            cv.Optional(CONF_TEXT_CELL, default=16): cv.one_of(16, 32, int=True),
            cv.Optional(CONF_TEXT_SPEED, default=80): cv.int_range(0, 100),
            cv.Optional(CONF_TEXT_MODE, default=1): cv.int_range(0, 8),
            cv.Optional(CONF_TEXT_COLOR_MODE, default=0): cv.int_range(0, 5),
            # -1 = im Web-UI gewaehlten Modus aus dem NVS nehmen; 0 klassisch, 1 Pixel-Text
            cv.Optional(CONF_RENDER_MODE, default=-1): cv.int_range(-1, 1),
            # Web-Server-Basis fuer die Malmodus-Seite (/mal) - kommt vom web_server
            cv.GenerateID(CONF_WEB_SERVER_BASE_ID): cv.use_id(web_server_base.WebServerBase),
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
    cg.add(var.set_render_mode_config(config[CONF_RENDER_MODE]))
    base = await cg.get_variable(config[CONF_WEB_SERVER_BASE_ID])
    cg.add(var.set_web_server_base(base))

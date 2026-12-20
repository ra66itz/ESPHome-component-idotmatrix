import esphome.codegen as cg
import esphome.config_validation as cv
from esphome.components import switch

from . import CONF_IDOTMATRIX_BLE, IDotMatrixBLE, idotmatrix_ble_ns

CODEOWNERS = ["@tilllt"]
DEPENDENCIES = ["idotmatrix_ble"]

CONF_SCREEN = "screen"

ScreenSwitch = idotmatrix_ble_ns.class_("ScreenSwitch", switch.Switch)

CONFIG_SCHEMA = cv.Schema(
    {
        cv.GenerateID(CONF_IDOTMATRIX_BLE): cv.use_id(IDotMatrixBLE),
        cv.Optional(CONF_SCREEN): switch.switch_schema(ScreenSwitch, icon="mdi:monitor"),
    }
).extend(cv.COMPONENT_SCHEMA)


async def to_code(config):
    parent = await cg.get_variable(config[CONF_IDOTMATRIX_BLE])
    conf = config.get(CONF_SCREEN)
    if conf is not None:
        var = await switch.new_switch(conf)
        await cg.register_parented(var, parent)

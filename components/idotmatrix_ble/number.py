import esphome.codegen as cg
import esphome.config_validation as cv
from esphome.components import number

from . import CONF_IDOTMATRIX_BLE, IDotMatrixBLE, idotmatrix_ble_ns

CODEOWNERS = ["@tilllt"]
DEPENDENCIES = ["idotmatrix_ble"]

CONF_BRIGHTNESS = "brightness"
CONF_TEXT_SPEED = "text_speed"
CONF_TEXT_MODE = "text_mode"
CONF_TEXT_COLOR_MODE = "text_color_mode"

BrightnessNumber = idotmatrix_ble_ns.class_("BrightnessNumber", number.Number)
TextSpeedNumber = idotmatrix_ble_ns.class_("TextSpeedNumber", number.Number)
TextModeNumber = idotmatrix_ble_ns.class_("TextModeNumber", number.Number)
TextColorModeNumber = idotmatrix_ble_ns.class_("TextColorModeNumber", number.Number)

# Schluessel -> (Bereich, Icon)
KEYS = {
    CONF_BRIGHTNESS: ((5, 100), "mdi:brightness-6"),
    CONF_TEXT_SPEED: ((0, 100), "mdi:speedometer"),
    CONF_TEXT_MODE: ((0, 8), "mdi:text-recognition"),
    CONF_TEXT_COLOR_MODE: ((0, 5), "mdi:palette"),
}
CLASSES = {
    CONF_BRIGHTNESS: BrightnessNumber,
    CONF_TEXT_SPEED: TextSpeedNumber,
    CONF_TEXT_MODE: TextModeNumber,
    CONF_TEXT_COLOR_MODE: TextColorModeNumber,
}

CONFIG_SCHEMA = cv.Schema(
    {
        cv.GenerateID(CONF_IDOTMATRIX_BLE): cv.use_id(IDotMatrixBLE),
        **{
            cv.Optional(key): number.number_schema(CLASSES[key], icon=icon)
            for key, (_, icon) in KEYS.items()
        },
    }
).extend(cv.COMPONENT_SCHEMA)


async def to_code(config):
    parent = await cg.get_variable(config[CONF_IDOTMATRIX_BLE])
    for key, ((lo, hi), _) in KEYS.items():
        conf = config.get(key)
        if conf is None:
            continue
        var = await number.new_number(conf, min_value=lo, max_value=hi, step=1)
        await cg.register_parented(var, parent)

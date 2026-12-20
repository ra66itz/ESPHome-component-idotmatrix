import esphome.codegen as cg
import esphome.config_validation as cv
from esphome.components import number

from . import CONF_IDOTMATRIX, IDotMatrix, idotmatrix_ns

CODEOWNERS = ["@tilllt"]
DEPENDENCIES = ["idotmatrix"]

CONF_BRIGHTNESS = "brightness"
CONF_TEXT_SPEED = "text_speed"

BrightnessNumber = idotmatrix_ns.class_("BrightnessNumber", number.Number)
TextSpeedNumber = idotmatrix_ns.class_("TextSpeedNumber", number.Number)

# Schluessel -> (Bereich, Icon)
KEYS = {
    CONF_BRIGHTNESS: ((5, 100), "mdi:brightness-6"),
    CONF_TEXT_SPEED: ((0, 100), "mdi:speedometer"),
}
CLASSES = {
    CONF_BRIGHTNESS: BrightnessNumber,
    CONF_TEXT_SPEED: TextSpeedNumber,
}

CONFIG_SCHEMA = cv.Schema(
    {
        cv.GenerateID(CONF_IDOTMATRIX): cv.use_id(IDotMatrix),
        **{
            cv.Optional(key): number.number_schema(CLASSES[key], icon=icon)
            for key, (_, icon) in KEYS.items()
        },
    }
).extend(cv.COMPONENT_SCHEMA)


async def to_code(config):
    parent = await cg.get_variable(config[CONF_IDOTMATRIX])
    for key, ((lo, hi), _) in KEYS.items():
        conf = config.get(key)
        if conf is None:
            continue
        var = await number.new_number(conf, min_value=lo, max_value=hi, step=1)
        await cg.register_parented(var, parent)

import esphome.codegen as cg
import esphome.config_validation as cv
from esphome.components import select

from . import CONF_IDOTMATRIX, IDotMatrix, idotmatrix_ns

CODEOWNERS = ["@tilllt"]
DEPENDENCIES = ["idotmatrix"]

CONF_TEXT_MODE = "text_mode"
CONF_TEXT_COLOR_MODE = "text_color_mode"

TextModeSelect = idotmatrix_ns.class_("TextModeSelect", select.Select)
TextColorModeSelect = idotmatrix_ns.class_("TextColorModeSelect", select.Select)

# Reihenfolge = Protokollwert (Textmodus 0..8)
TEXT_MODE_OPTIONS = [
    "Feststehend",
    "Laufschrift",
    "Rückwärts",
    "Senkrecht hoch",
    "Senkrecht runter",
    "Blinken",
    "Verblassen",
    "Tetris",
    "Füllen",
]
# Reihenfolge = Protokollwert (Farbmodus 0..5)
TEXT_COLOR_MODE_OPTIONS = [
    "Weiß",
    "Eigene Farbe",
    "Regenbogen",
    "Regenbogen 2",
    "Regenbogen 3",
    "Regenbogen 4",
]

KEYS = {
    CONF_TEXT_MODE: (TextModeSelect, TEXT_MODE_OPTIONS, "mdi:text-recognition"),
    CONF_TEXT_COLOR_MODE: (TextColorModeSelect, TEXT_COLOR_MODE_OPTIONS, "mdi:palette"),
}

CONFIG_SCHEMA = cv.Schema(
    {
        cv.GenerateID(CONF_IDOTMATRIX): cv.use_id(IDotMatrix),
        **{
            cv.Optional(key): select.select_schema(cls, icon=icon)
            for key, (cls, _options, icon) in KEYS.items()
        },
    }
).extend(cv.COMPONENT_SCHEMA)


async def to_code(config):
    parent = await cg.get_variable(config[CONF_IDOTMATRIX])
    for key, (_cls, options, _icon) in KEYS.items():
        conf = config.get(key)
        if conf is None:
            continue
        var = await select.new_select(conf, options=options, fixed_options=True)
        await cg.register_parented(var, parent)
        if key == CONF_TEXT_MODE:
            cg.add(parent.set_text_mode_select(var))
        else:
            cg.add(parent.set_text_color_mode_select(var))

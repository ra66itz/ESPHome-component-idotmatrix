import esphome.codegen as cg
import esphome.config_validation as cv
from esphome.components import select

from . import CONF_IDOTMATRIX, IDotMatrix, idotmatrix_ns

CODEOWNERS = ["@tilllt"]
DEPENDENCIES = ["idotmatrix"]

CONF_TEXT_MODE = "text_mode"
CONF_TEXT_COLOR_MODE = "text_color_mode"
CONF_FONT = "font"
CONF_TEXT_SIZE = "text_size"
CONF_RENDER_MODE = "render_mode"

TextModeSelect = idotmatrix_ns.class_("TextModeSelect", select.Select)
TextColorModeSelect = idotmatrix_ns.class_("TextColorModeSelect", select.Select)
FontSelect = idotmatrix_ns.class_("FontSelect", select.Select)
TextSizeSelect = idotmatrix_ns.class_("TextSizeSelect", select.Select)
RenderModeSelect = idotmatrix_ns.class_("RenderModeSelect", select.Select)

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

# Reihenfolge = Index in FONTS[] (components/idotmatrix/fonts.h)
FONT_OPTIONS = ["Standard", "Fett", "Arcade", "Schmal", "Tiny5"]
TEXT_SIZE_OPTIONS = ["Klein (8x16)", "Groß (16x32)"]
# 0 = Panel-Textmodus (8x16-Zellen), 1 = Pixel-Text auf dem ESP32 (3x5, 32x32)
RENDER_MODE_OPTIONS = ["Klassisch (Panel-Text)", "Pixel-Text (3x5, mehr Text)"]

KEYS = {
    CONF_TEXT_MODE: (TextModeSelect, TEXT_MODE_OPTIONS, "mdi:text-recognition", "set_text_mode_select"),
    CONF_TEXT_COLOR_MODE: (TextColorModeSelect, TEXT_COLOR_MODE_OPTIONS, "mdi:palette", "set_text_color_mode_select"),
    CONF_FONT: (FontSelect, FONT_OPTIONS, "mdi:format-font", "set_font_select"),
    CONF_TEXT_SIZE: (TextSizeSelect, TEXT_SIZE_OPTIONS, "mdi:format-size", "set_text_size_select"),
    CONF_RENDER_MODE: (RenderModeSelect, RENDER_MODE_OPTIONS, "mdi:format-text-wrapping-wrap", "set_render_mode_select"),
}

CONFIG_SCHEMA = cv.Schema(
    {
        cv.GenerateID(CONF_IDOTMATRIX): cv.use_id(IDotMatrix),
        **{
            cv.Optional(key): select.select_schema(cls, icon=icon)
            for key, (cls, _options, icon, _setter) in KEYS.items()
        },
    }
).extend(cv.COMPONENT_SCHEMA)


async def to_code(config):
    parent = await cg.get_variable(config[CONF_IDOTMATRIX])
    for key, (_cls, options, _icon, setter) in KEYS.items():
        conf = config.get(key)
        if conf is None:
            continue
        var = await select.new_select(conf, options=options, fixed_options=True)
        await cg.register_parented(var, parent)
        cg.add(getattr(parent, setter)(var))

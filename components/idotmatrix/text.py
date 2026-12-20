import esphome.codegen as cg
import esphome.config_validation as cv
from esphome.components import text

from . import CONF_IDOTMATRIX, IDotMatrix, idotmatrix_ns

CODEOWNERS = ["@tilllt"]
DEPENDENCIES = ["idotmatrix"]

CONF_KIND = "kind"

ShowText = idotmatrix_ns.class_("ShowText", text.Text)
MacAddressText = idotmatrix_ns.class_("MacAddressText", text.Text)

BASE = {cv.GenerateID(CONF_IDOTMATRIX): cv.use_id(IDotMatrix)}

# kind: text (Standard) = Lauftext anzeigen
SHOW_TEXT_SCHEMA = text.text_schema(ShowText, mode="text", icon="mdi:message-text").extend(
    {
        **BASE,
        cv.Optional(CONF_KIND, default="text"): cv.one_of("text"),
        cv.Optional("max_length", default=200): cv.int_range(1, 255),
    }
)

# kind: panel_address = BLE-Adresse des Panels (z. B. AA:BB:CC:DD:EE:FF)
MAC_SCHEMA = text.text_schema(MacAddressText, mode="text", icon="mdi:bluetooth-connect").extend(
    {
        **BASE,
        cv.Optional(CONF_KIND, default="panel_address"): cv.one_of("panel_address"),
        cv.Optional("max_length", default=17): cv.int_range(1, 255),
    }
)

CONFIG_SCHEMA = cv.typed_schema(
    {"text": SHOW_TEXT_SCHEMA, "panel_address": MAC_SCHEMA},
    key=CONF_KIND,
    default_type="text",
)


async def to_code(config):
    parent = await cg.get_variable(config[CONF_IDOTMATRIX])
    var = await text.new_text(config, max_length=config["max_length"])
    await cg.register_parented(var, parent)
    if config[CONF_KIND] == "panel_address":
        cg.add(parent.set_mac_text(var))

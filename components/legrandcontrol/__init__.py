"""legrandControl: grupy i pozycje kontrolera (schemat, ikony mdi:, numeracja), stany i akcje HA z C++.

Silnik (ekran, LVGL, czcionki tekstu, enkoder, pierścień LED, wygaszacz) jest w pakiecie YAML
(legrandcontrol.yaml); ten komponent opisuje, co jest na pierścieniu.
"""

from pathlib import Path

import esphome.codegen as cg
import esphome.config_validation as cv
from esphome.components import font, number, switch
from esphome.const import CONF_ID

CODEOWNERS = ["@brandon"]
DEPENDENCIES = ["api", "font", "number", "switch"]
AUTO_LOAD = ["json"]

ns = cg.esphome_ns.namespace("legrandcontrol")
LegrandControl = ns.class_("LegrandControl", cg.Component)

MDI_TTF = Path(__file__).resolve().parents[2] / "fonts" / "materialdesignicons-webfont.ttf"

# rodzaje pozycji (ent_kind w nav.yaml)
K_TOGGLE, K_DIMMER, K_SHUTTER, K_GARAGE, K_CLIMATE, K_SENSOR = 0, 1, 2, 3, 4, 5
K_FORECAST, K_WASTE = 8, 14
# rodzaje grup (C++: LegrandControl::add_group)
G_NORMAL, G_CALENDAR, G_SAVER, G_WASTE, G_ENERGY, G_SETTINGS = 0, 1, 2, 3, 4, 5
ROLES = ["light", "cover", "heat", "cool", "energy", "system"]

_MDI = None


def _mdi_map():
    global _MDI
    if _MDI is None:
        import freetype

        face = freetype.Face(str(MDI_TTF))
        _MDI = {}
        code, idx = face.get_first_char()
        while idx:
            _MDI[face.get_glyph_name(idx).decode()] = code
            code, idx = face.get_next_char(code, idx)
    return _MDI


def mdi_icon(value):
    """mdi:nazwa -> kod znaku (int)."""
    value = cv.string_strict(value)
    if not value.startswith("mdi:"):
        raise cv.Invalid("ikona w formacie mdi:nazwa (np. mdi:lightbulb), nazwy: https://pictogrammers.com/library/mdi/")
    cp = _mdi_map().get(value[4:])
    if cp is None:
        raise cv.Invalid(f"nieznana ikona {value} (nazwy: https://pictogrammers.com/library/mdi/)")
    return cp


def domain_entity(*domains):
    def validator(value):
        value = cv.entity_id(value)
        if value.split(".")[0] not in domains:
            raise cv.Invalid(f"oczekiwano encji {' / '.join(d + '.*' for d in domains)}, jest {value}")
        return value

    return validator


def rgb_color(value):
    value = cv.string_strict(value).strip()
    if value in ("empty", "pusty", "1"):
        return 1
    if value.startswith("#"):
        value = "0x" + value[1:]
    try:
        v = int(value, 16)
    except ValueError as err:
        raise cv.Invalid("kolor #RRGGBB albo 'empty' (pusty krążek)") from err
    return v if v > 1 else 2


ITEM_BASE = {
    cv.Optional("title"): cv.string,
    cv.Optional("room"): cv.string,
    cv.Optional("caption"): cv.string,
    cv.Optional("saver_ignore", default=False): cv.boolean,
}
ITEM_TYPES = {
    "toggle": (K_TOGGLE, ("switch", "light", "input_boolean", "fan"), {cv.Required("icon"): mdi_icon}),
    "dimmer": (K_DIMMER, ("light",), {}),
    "shutter": (K_SHUTTER, ("cover",), {}),
    "garage": (
        K_GARAGE,
        ("cover",),
        {
            cv.Optional("style", default="garage"): cv.one_of("garage", "gate", "door", lower=True),
            cv.Optional("obstacle"): domain_entity("binary_sensor"),
        },
    ),
    "climate": (K_CLIMATE, ("climate",), {cv.Optional("window"): domain_entity("binary_sensor")}),
    "sensor": (
        K_SENSOR,
        ("sensor",),
        {
            cv.Optional("icon", default="mdi:thermometer"): mdi_icon,
            cv.Optional("unit", default=""): cv.string,
            cv.Optional("dec", default=1): cv.int_range(0, 3),
            cv.Optional("warn_below"): cv.float_,
            cv.Optional("alarm_below"): cv.float_,
        },
    ),
    "forecast": (K_FORECAST, ("weather",), {}),
}


def validate_item(value):
    if not isinstance(value, dict):
        raise cv.Invalid("pozycja: np. { dimmer: light.stol }")
    types = [t for t in ITEM_TYPES if t in value]
    if len(types) != 1:
        raise cv.Invalid(f"pozycja musi mieć dokładnie jeden rodzaj: {', '.join(ITEM_TYPES)}")
    t = types[0]
    kind, domains, extra = ITEM_TYPES[t]
    schema = cv.Schema({cv.Required(t): domain_entity(*domains), **ITEM_BASE, **extra})
    out = schema(value)
    out["_type"] = t
    out["_kind"] = kind
    return out


WASTE_ITEM = cv.Schema(
    {
        cv.Required("fraction"): domain_entity("sensor"),
        cv.Required("title"): cv.string,
        cv.Optional("icon", default="mdi:trash-can"): mdi_icon,
        cv.Optional("color"): rgb_color,
    }
)

GROUP_TYPES = {
    "group": cv.Schema(
        {
            cv.Required("name"): cv.string,
            cv.Required("icon"): mdi_icon,
            cv.Optional("role", default="system"): cv.one_of(*ROLES, lower=True),
            cv.Required("items"): cv.All(cv.ensure_list(validate_item), cv.Length(min=1, max=12)),
        }
    ),
    "saver": cv.Schema(
        {
            cv.Optional("name", default="WYGASZACZ"): cv.string,
            cv.Optional("icon", default="mdi:power-sleep"): mdi_icon,
        }
    ),
    "calendar": cv.Schema(
        {
            cv.Optional("name", default="KALENDARZ"): cv.string,
            cv.Optional("icon", default="mdi:calendar"): mdi_icon,
            cv.Required("entities"): cv.ensure_list(domain_entity("calendar")),
            cv.Optional("hours", default=168): cv.int_range(1, 24 * 31),
            cv.Optional("max", default=12): cv.int_range(1, 12),
            cv.Optional("relative_hours", default=3): cv.int_range(0, 48),
        }
    ),
    "waste": cv.Schema(
        {
            cv.Optional("name", default="ŚMIECI"): cv.string,
            cv.Optional("icon", default="mdi:trash-can"): mdi_icon,
            cv.Optional("today_until", default=8): cv.int_range(0, 23),
            cv.Optional("wake_hour", default=18): cv.int_range(0, 23),
            cv.Required("items"): cv.All(cv.ensure_list(WASTE_ITEM), cv.Length(min=1, max=12)),
        }
    ),
    "energy": cv.Schema(
        {
            cv.Optional("name", default="ENERGIA"): cv.string,
            cv.Optional("icon", default="mdi:lightning-bolt"): mdi_icon,
            cv.Required("grid_import"): domain_entity("sensor"),
            cv.Required("grid_export"): domain_entity("sensor"),
            cv.Optional("pv"): domain_entity("sensor"),
            cv.Optional("load"): domain_entity("sensor"),
            cv.Optional("pv_today"): domain_entity("sensor"),
            cv.Optional("import_max", default=5.0): cv.positive_float,
            cv.Optional("export_max", default=5.0): cv.positive_float,
            cv.Optional("pv_max", default=6.0): cv.positive_float,
            cv.Optional("load_max", default=5.0): cv.positive_float,
            cv.Optional("surplus_kw", default=1.5): cv.positive_float,
            cv.Optional("import_warn_kw", default=2.0): cv.positive_float,
            cv.Optional("hysteresis_kw", default=0.3): cv.positive_float,
            cv.Optional("trend_min", default=5): cv.int_range(1, 60),
            cv.Optional("stale_min", default=15): cv.int_range(1, 240),
        }
    ),
    "settings": cv.Schema(
        {
            cv.Optional("name", default="USTAWIENIA"): cv.string,
            cv.Optional("icon", default="mdi:cog"): mdi_icon,
        }
    ),
}


def validate_group(value):
    if not isinstance(value, dict):
        raise cv.Invalid("grupa: np. { name: OŚWIETLENIE, icon: mdi:lightbulb-group, items: [...] }")
    value = dict(value)
    t = cv.one_of(*GROUP_TYPES, lower=True)(value.pop("type", "group"))
    out = GROUP_TYPES[t](value)
    out["_type"] = t
    return out


def validate_config(config):
    seen = {}
    for g in config["groups"]:
        for it in g.get("items", []):
            if "_type" in it:
                ent = it[it["_type"]]
                if ent in seen and it["_type"] != "forecast":
                    raise cv.Invalid(f"encja {ent} jest na pierścieniu dwa razy")
                seen[ent] = True
    if sum(1 for g in config["groups"] if g["_type"] == "calendar") > 1:
        raise cv.Invalid("obecnie jedna grupa kalendarza na urządzenie")
    if sum(1 for g in config["groups"] if g["_type"] in ("waste", "energy", "settings", "saver") ) != len(
        {g["_type"] for g in config["groups"] if g["_type"] in ("waste", "energy", "settings", "saver")}
    ):
        raise cv.Invalid("grupy saver, waste, energy i settings mogą wystąpić najwyżej raz")
    return config


CONFIG_SCHEMA = cv.All(
    cv.Schema(
        {
            cv.GenerateID(): cv.declare_id(LegrandControl),
            cv.Optional("saver", default={}): cv.Schema(
                {
                    cv.Optional("temp_in"): cv.entity_id,
                    cv.Optional("temp_in_attribute", default=""): cv.string,
                    cv.Optional("temp_out"): cv.entity_id,
                }
            ),
            cv.Required("groups"): cv.All(cv.ensure_list(validate_group), cv.Length(min=1, max=16)),
            # elementy silnika (legrandcontrol.yaml); zwykle bez zmian
            cv.Optional("font_icon", default="f_icon"): cv.use_id(font.Font),
            cv.Optional("font_icon_group", default="f_icon_l"): cv.use_id(font.Font),
            cv.Optional("font_icon_state", default="f_icon_xl"): cv.use_id(font.Font),
            cv.Optional("saver_min", default="saver_min"): cv.use_id(number.Number),
            cv.Optional("saver_bright", default="saver_bright"): cv.use_id(number.Number),
            cv.Optional("saver_off_min", default="saver_off_min"): cv.use_id(number.Number),
            cv.Optional("accent_hue", default="accent_hue"): cv.use_id(number.Number),
            cv.Optional("led_bright", default="led_bright_n"): cv.use_id(number.Number),
            cv.Optional("forecast_colors", default="fc_thermal_sw"): cv.use_id(switch.Switch),
        }
    ).extend(cv.COMPONENT_SCHEMA),
    validate_config,
)


def _u8(cp):
    return chr(cp) if cp else ""


async def _icon_font(name, size, cps):
    conf = font.CONFIG_SCHEMA(
        {
            "id": name,
            "raw_data_id": name + "_data",
            "raw_glyph_id": name + "_glyphs",
            "file": str(MDI_TTF),
            "size": size,
            "bpp": 4,
            "glyphs": [chr(c) for c in sorted(cps)],
        }
    )
    await font.to_code(conf)
    return await cg.get_variable(conf[CONF_ID])


async def to_code(config):
    var = cg.new_Pvariable(config[CONF_ID])
    await cg.register_component(var, config)
    cg.add_define("USE_API_HOMEASSISTANT_STATES")
    cg.add_define("USE_API_HOMEASSISTANT_SERVICES")

    sv = config["saver"]
    cg.add(var.set_saver_temps(sv.get("temp_in", ""), sv["temp_in_attribute"], sv.get("temp_out", "")))

    ic_small, ic_group, ic_state = set(), set(), set()
    for g in config["groups"]:
        t = g["_type"]
        ic_group.add(g["icon"])
        if t == "group":
            cg.add(var.add_group(G_NORMAL, g["name"], _u8(g["icon"]), ROLES.index(g["role"])))
            for it in g["items"]:
                kind = it["_kind"]
                icon = it.get("icon", 0)
                if kind == K_TOGGLE:
                    ic_state.add(icon)
                elif kind == K_SENSOR:
                    ic_small.add(icon)
                extra = it.get("style", "") if kind == K_GARAGE else ""
                flag = it.get("obstacle", it.get("window", ""))
                cg.add(
                    var.add_item(
                        kind,
                        it[it["_type"]],
                        it.get("title", ""),
                        it.get("room", ""),
                        it.get("caption", ""),
                        _u8(icon),
                        it.get("unit", ""),
                        extra,
                        flag,
                        it.get("dec", 0),
                        it.get("warn_below", -1e9),
                        it.get("alarm_below", -1e9),
                        it["saver_ignore"],
                        0,
                    )
                )
        elif t == "saver":
            cg.add(var.add_group(G_SAVER, g["name"], _u8(g["icon"]), ROLES.index("system")))
        elif t == "calendar":
            cg.add(var.add_group(G_CALENDAR, g["name"], _u8(g["icon"]), ROLES.index("system")))
            cg.add(var.set_calendar(",".join(g["entities"]), g["hours"], g["max"], g["relative_hours"]))
        elif t == "waste":
            cg.add(var.add_group(G_WASTE, g["name"], _u8(g["icon"]), ROLES.index("system")))
            cg.add(var.set_waste(g["today_until"], g["wake_hour"]))
            for it in g["items"]:
                ic_small.add(it["icon"])
                cg.add(
                    var.add_item(
                        K_WASTE, it["fraction"], it["title"], "", "", _u8(it["icon"]), "", "", "", 0, -1e9, -1e9,
                        False, it.get("color", 0x64748B),
                    )
                )
        elif t == "energy":
            cg.add(var.add_group(G_ENERGY, g["name"], _u8(g["icon"]), ROLES.index("energy")))
            cg.add(
                var.set_energy(
                    g["grid_import"], g["grid_export"], g.get("pv", ""), g.get("load", ""), g.get("pv_today", ""),
                    g["import_max"], g["export_max"], g["pv_max"], g["load_max"], g["surplus_kw"],
                    g["import_warn_kw"], g["hysteresis_kw"], g["trend_min"], g["stale_min"],
                )
            )
        elif t == "settings":
            cg.add(var.add_group(G_SETTINGS, g["name"], _u8(g["icon"]), ROLES.index("system")))

    cg.add(
        var.set_settings_entities(
            await cg.get_variable(config["saver_min"]),
            await cg.get_variable(config["saver_bright"]),
            await cg.get_variable(config["saver_off_min"]),
            await cg.get_variable(config["accent_hue"]),
            await cg.get_variable(config["led_bright"]),
            await cg.get_variable(config["forecast_colors"]),
        )
    )
    # czcionki ikon z konfiguracji: dołączane jako zapasowe (fallback) do czcionek ikon silnika
    for cps, size, base, name in (
        (ic_small, 34, "font_icon", "lc_icons_34"),
        (ic_group, 64, "font_icon_group", "lc_icons_64"),
        (ic_state, 76, "font_icon_state", "lc_icons_76"),
    ):
        cps.discard(0)
        if cps:
            f = await _icon_font(name, size, cps)
            cg.add(var.add_icon_fallback(await cg.get_variable(config[base]), f))

"""HVAC Drawer Tessera plugin: ESPHome component registration."""
import esphome.codegen as cg
import esphome.config_validation as cv
from esphome.components import smart_display
from esphome.const import CONF_ID

DEPENDENCIES = ["smart_display"]

hvac_drawer_ns = cg.esphome_ns.namespace("hvac_drawer")
HvacDrawerPlugin = hvac_drawer_ns.class_("HvacDrawerPlugin", cg.Component)

CONFIG_SCHEMA = cv.Schema({cv.GenerateID(): cv.declare_id(HvacDrawerPlugin)}).extend(cv.COMPONENT_SCHEMA)


async def to_code(config):
    var = cg.new_Pvariable(config[CONF_ID])
    await cg.register_component(var, config)
    await smart_display.register_plugin(var, __file__)

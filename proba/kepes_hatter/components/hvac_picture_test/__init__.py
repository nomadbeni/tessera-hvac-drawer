"""HVAC picture background test, a Tessera plugin: ESPHome component registration."""
import esphome.codegen as cg
import esphome.config_validation as cv
from esphome.components import smart_display
from esphome.const import CONF_ID

DEPENDENCIES = ["smart_display"]

hvac_picture_test_ns = cg.esphome_ns.namespace("hvac_picture_test")
PictureTestPlugin = hvac_picture_test_ns.class_("PictureTestPlugin", cg.Component)

CONFIG_SCHEMA = cv.Schema({cv.GenerateID(): cv.declare_id(PictureTestPlugin)}).extend(cv.COMPONENT_SCHEMA)


async def to_code(config):
    var = cg.new_Pvariable(config[CONF_ID])
    await cg.register_component(var, config)
    await smart_display.register_plugin(var, __file__)

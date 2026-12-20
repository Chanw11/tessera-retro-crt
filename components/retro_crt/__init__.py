"""Register the Retro CRT standalone step with Tessera's screensaver host."""

import esphome.codegen as cg
import esphome.config_validation as cv
from esphome.components import smart_display
from esphome.const import CONF_ID

DEPENDENCIES = ["smart_display"]

retro_crt = cg.esphome_ns.namespace("retro_crt")
RetroCrt = retro_crt.class_("RetroCrt", cg.Component)
CONFIG_SCHEMA = cv.Schema({cv.GenerateID(): cv.declare_id(RetroCrt)}).extend(cv.COMPONENT_SCHEMA)


async def to_code(config):
    plugin = cg.new_Pvariable(config[CONF_ID])
    await cg.register_component(plugin, config)
    await smart_display.register_plugin(plugin, __file__)

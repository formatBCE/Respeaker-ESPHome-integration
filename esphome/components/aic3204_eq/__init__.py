import esphome.codegen as cg
from esphome.components import i2c
import esphome.config_validation as cv
from esphome.const import CONF_ID

CODEOWNERS = ["@formatBCE"]
DEPENDENCIES = ["i2c"]
AUTO_LOAD = ["dac_eq"]

aic3204_eq_ns = cg.esphome_ns.namespace("aic3204_eq")
AIC3204Eq = aic3204_eq_ns.class_("AIC3204Eq", cg.Component, i2c.I2CDevice)

# The same chip and address as the stock `aic3204` audio DAC, which must also be configured
CONFIG_SCHEMA = (
    cv.Schema({cv.GenerateID(): cv.declare_id(AIC3204Eq)})
    .extend(cv.COMPONENT_SCHEMA)
    .extend(i2c.i2c_device_schema(0x18))
)


async def to_code(config):
    var = cg.new_Pvariable(config[CONF_ID])
    await cg.register_component(var, config)
    await i2c.register_i2c_device(var, config)

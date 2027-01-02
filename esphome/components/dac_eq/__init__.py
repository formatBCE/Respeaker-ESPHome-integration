"""The filter calculations and the settings that the DAC equalizers share.

aic3204_eq and aic3104 load this component. It has no configuration.
"""

import esphome.config_validation as cv

CODEOWNERS = ["@formatBCE"]

CONFIG_SCHEMA = cv.Schema({})


async def to_code(config):
    pass

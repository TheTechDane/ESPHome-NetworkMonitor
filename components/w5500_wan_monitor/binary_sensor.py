import esphome.codegen as cg
import esphome.config_validation as cv
from esphome.components import binary_sensor
from esphome.const import (
    DEVICE_CLASS_CONNECTIVITY,
    ENTITY_CATEGORY_DIAGNOSTIC,
)
from . import CONF_W5500_WAN_MONITOR_ID, W5500WanMonitor

DEPENDENCIES = ["w5500_wan_monitor"]

CONF_ETHERNET_LINK = "ethernet_link"
CONF_WAN_ONLINE = "wan_online"
CONF_DNS_OK = "dns_ok"
CONF_HTTP_OK = "http_ok"

CONFIG_SCHEMA = cv.Schema(
    {
        cv.GenerateID(CONF_W5500_WAN_MONITOR_ID): cv.use_id(W5500WanMonitor),
        cv.Optional(CONF_ETHERNET_LINK): binary_sensor.binary_sensor_schema(
            device_class=DEVICE_CLASS_CONNECTIVITY,
            icon="mdi:ethernet",
            entity_category=ENTITY_CATEGORY_DIAGNOSTIC,
        ),
        cv.Optional(CONF_WAN_ONLINE): binary_sensor.binary_sensor_schema(
            device_class=DEVICE_CLASS_CONNECTIVITY,
            icon="mdi:wan",
        ),
        cv.Optional(CONF_DNS_OK): binary_sensor.binary_sensor_schema(
            device_class=DEVICE_CLASS_CONNECTIVITY,
            icon="mdi:dns",
        ),
        cv.Optional(CONF_HTTP_OK): binary_sensor.binary_sensor_schema(
            device_class=DEVICE_CLASS_CONNECTIVITY,
            icon="mdi:web",
        ),
    }
)

BINARY_SENSOR_SETTERS = [
    (CONF_ETHERNET_LINK, "set_ethernet_link_sensor"),
    (CONF_WAN_ONLINE, "set_wan_online_sensor"),
    (CONF_DNS_OK, "set_dns_ok_sensor"),
    (CONF_HTTP_OK, "set_http_ok_sensor"),
]


async def to_code(config):
    parent = await cg.get_variable(config[CONF_W5500_WAN_MONITOR_ID])
    for key, setter in BINARY_SENSOR_SETTERS:
        if key in config:
            bsens = await binary_sensor.new_binary_sensor(config[key])
            cg.add(getattr(parent, setter)(bsens))

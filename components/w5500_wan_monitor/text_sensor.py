import esphome.codegen as cg
import esphome.config_validation as cv
from esphome.components import text_sensor
from esphome.const import ENTITY_CATEGORY_DIAGNOSTIC
from . import CONF_W5500_WAN_MONITOR_ID, W5500WanMonitor

DEPENDENCIES = ["w5500_wan_monitor"]

CONF_LINK_INFO = "link_info"
CONF_WAN_IP = "wan_ip"
CONF_GATEWAY_IP = "gateway_ip"
CONF_DNS_SERVER = "dns_server"
CONF_STATUS_SUMMARY = "status_summary"

CONFIG_SCHEMA = cv.Schema(
    {
        cv.GenerateID(CONF_W5500_WAN_MONITOR_ID): cv.use_id(W5500WanMonitor),
        cv.Optional(CONF_LINK_INFO): text_sensor.text_sensor_schema(
            icon="mdi:ethernet-cable",
            entity_category=ENTITY_CATEGORY_DIAGNOSTIC,
        ),
        cv.Optional(CONF_WAN_IP): text_sensor.text_sensor_schema(
            icon="mdi:ip-network",
            entity_category=ENTITY_CATEGORY_DIAGNOSTIC,
        ),
        cv.Optional(CONF_GATEWAY_IP): text_sensor.text_sensor_schema(
            icon="mdi:router-network",
            entity_category=ENTITY_CATEGORY_DIAGNOSTIC,
        ),
        cv.Optional(CONF_DNS_SERVER): text_sensor.text_sensor_schema(
            icon="mdi:dns-outline",
            entity_category=ENTITY_CATEGORY_DIAGNOSTIC,
        ),
        cv.Optional(CONF_STATUS_SUMMARY): text_sensor.text_sensor_schema(
            icon="mdi:heart-pulse",
        ),
    }
)

TEXT_SENSOR_SETTERS = [
    (CONF_LINK_INFO, "set_link_info_sensor"),
    (CONF_WAN_IP, "set_wan_ip_sensor"),
    (CONF_GATEWAY_IP, "set_gateway_ip_sensor"),
    (CONF_DNS_SERVER, "set_dns_server_sensor"),
    (CONF_STATUS_SUMMARY, "set_status_summary_sensor"),
]


async def to_code(config):
    parent = await cg.get_variable(config[CONF_W5500_WAN_MONITOR_ID])
    for key, setter in TEXT_SENSOR_SETTERS:
        if key in config:
            tsens = await text_sensor.new_text_sensor(config[key])
            cg.add(getattr(parent, setter)(tsens))

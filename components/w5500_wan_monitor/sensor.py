import esphome.codegen as cg
import esphome.config_validation as cv
from esphome.components import sensor
from esphome.const import (
    DEVICE_CLASS_DURATION,
    ENTITY_CATEGORY_DIAGNOSTIC,
    STATE_CLASS_MEASUREMENT,
    STATE_CLASS_TOTAL_INCREASING,
    UNIT_MILLISECOND,
    UNIT_PERCENT,
    UNIT_SECOND,
)
from . import CONF_W5500_WAN_MONITOR_ID, W5500WanMonitor

DEPENDENCIES = ["w5500_wan_monitor"]

CONF_GATEWAY_PING = "gateway_ping"
CONF_GATEWAY_PACKET_LOSS = "gateway_packet_loss"
CONF_PRIMARY_PING = "primary_ping"
CONF_PRIMARY_JITTER = "primary_jitter"
CONF_PRIMARY_PACKET_LOSS = "primary_packet_loss"
CONF_SECONDARY_PING = "secondary_ping"
CONF_SECONDARY_PACKET_LOSS = "secondary_packet_loss"
CONF_DNS_LATENCY = "dns_latency"
CONF_HTTP_LATENCY = "http_latency"
CONF_OUTAGE_COUNT = "outage_count"
CONF_LAST_OUTAGE_DURATION = "last_outage_duration"
CONF_TOTAL_DOWNTIME = "total_downtime"
CONF_UPTIME_PERCENT = "uptime_percent"

CONFIG_SCHEMA = cv.Schema(
    {
        cv.GenerateID(CONF_W5500_WAN_MONITOR_ID): cv.use_id(W5500WanMonitor),
        cv.Optional(CONF_GATEWAY_PING): sensor.sensor_schema(
            unit_of_measurement=UNIT_MILLISECOND,
            icon="mdi:router-network",
            accuracy_decimals=1,
            device_class=DEVICE_CLASS_DURATION,
            state_class=STATE_CLASS_MEASUREMENT,
        ),
        cv.Optional(CONF_GATEWAY_PACKET_LOSS): sensor.sensor_schema(
            unit_of_measurement=UNIT_PERCENT,
            icon="mdi:network-strength-alert",
            accuracy_decimals=1,
            state_class=STATE_CLASS_MEASUREMENT,
        ),
        cv.Optional(CONF_PRIMARY_PING): sensor.sensor_schema(
            unit_of_measurement=UNIT_MILLISECOND,
            icon="mdi:speedometer",
            accuracy_decimals=1,
            device_class=DEVICE_CLASS_DURATION,
            state_class=STATE_CLASS_MEASUREMENT,
        ),
        cv.Optional(CONF_PRIMARY_JITTER): sensor.sensor_schema(
            unit_of_measurement=UNIT_MILLISECOND,
            icon="mdi:pulse",
            accuracy_decimals=1,
            device_class=DEVICE_CLASS_DURATION,
            state_class=STATE_CLASS_MEASUREMENT,
        ),
        cv.Optional(CONF_PRIMARY_PACKET_LOSS): sensor.sensor_schema(
            unit_of_measurement=UNIT_PERCENT,
            icon="mdi:network-strength-off-outline",
            accuracy_decimals=1,
            state_class=STATE_CLASS_MEASUREMENT,
        ),
        cv.Optional(CONF_SECONDARY_PING): sensor.sensor_schema(
            unit_of_measurement=UNIT_MILLISECOND,
            icon="mdi:speedometer-medium",
            accuracy_decimals=1,
            device_class=DEVICE_CLASS_DURATION,
            state_class=STATE_CLASS_MEASUREMENT,
        ),
        cv.Optional(CONF_SECONDARY_PACKET_LOSS): sensor.sensor_schema(
            unit_of_measurement=UNIT_PERCENT,
            icon="mdi:network-strength-off-outline",
            accuracy_decimals=1,
            state_class=STATE_CLASS_MEASUREMENT,
        ),
        cv.Optional(CONF_DNS_LATENCY): sensor.sensor_schema(
            unit_of_measurement=UNIT_MILLISECOND,
            icon="mdi:dns",
            accuracy_decimals=1,
            device_class=DEVICE_CLASS_DURATION,
            state_class=STATE_CLASS_MEASUREMENT,
        ),
        cv.Optional(CONF_HTTP_LATENCY): sensor.sensor_schema(
            unit_of_measurement=UNIT_MILLISECOND,
            icon="mdi:web-check",
            accuracy_decimals=1,
            device_class=DEVICE_CLASS_DURATION,
            state_class=STATE_CLASS_MEASUREMENT,
        ),
        cv.Optional(CONF_OUTAGE_COUNT): sensor.sensor_schema(
            icon="mdi:alert-octagon-outline",
            accuracy_decimals=0,
            state_class=STATE_CLASS_TOTAL_INCREASING,
        ),
        cv.Optional(CONF_LAST_OUTAGE_DURATION): sensor.sensor_schema(
            unit_of_measurement=UNIT_SECOND,
            icon="mdi:timer-alert-outline",
            accuracy_decimals=0,
            device_class=DEVICE_CLASS_DURATION,
            state_class=STATE_CLASS_MEASUREMENT,
        ),
        cv.Optional(CONF_TOTAL_DOWNTIME): sensor.sensor_schema(
            unit_of_measurement=UNIT_SECOND,
            icon="mdi:clock-alert-outline",
            accuracy_decimals=0,
            device_class=DEVICE_CLASS_DURATION,
            state_class=STATE_CLASS_TOTAL_INCREASING,
        ),
        cv.Optional(CONF_UPTIME_PERCENT): sensor.sensor_schema(
            unit_of_measurement=UNIT_PERCENT,
            icon="mdi:check-decagram",
            accuracy_decimals=2,
            state_class=STATE_CLASS_MEASUREMENT,
            entity_category=ENTITY_CATEGORY_DIAGNOSTIC,
        ),
    }
)

SENSOR_SETTERS = [
    (CONF_GATEWAY_PING, "set_gateway_ping_sensor"),
    (CONF_GATEWAY_PACKET_LOSS, "set_gateway_packet_loss_sensor"),
    (CONF_PRIMARY_PING, "set_primary_ping_sensor"),
    (CONF_PRIMARY_JITTER, "set_primary_jitter_sensor"),
    (CONF_PRIMARY_PACKET_LOSS, "set_primary_packet_loss_sensor"),
    (CONF_SECONDARY_PING, "set_secondary_ping_sensor"),
    (CONF_SECONDARY_PACKET_LOSS, "set_secondary_packet_loss_sensor"),
    (CONF_DNS_LATENCY, "set_dns_latency_sensor"),
    (CONF_HTTP_LATENCY, "set_http_latency_sensor"),
    (CONF_OUTAGE_COUNT, "set_outage_count_sensor"),
    (CONF_LAST_OUTAGE_DURATION, "set_last_outage_duration_sensor"),
    (CONF_TOTAL_DOWNTIME, "set_total_downtime_sensor"),
    (CONF_UPTIME_PERCENT, "set_uptime_percent_sensor"),
]


async def to_code(config):
    parent = await cg.get_variable(config[CONF_W5500_WAN_MONITOR_ID])
    for key, setter in SENSOR_SETTERS:
        if key in config:
            sens = await sensor.new_sensor(config[key])
            cg.add(getattr(parent, setter)(sens))

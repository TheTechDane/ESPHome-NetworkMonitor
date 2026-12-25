import esphome.codegen as cg
import esphome.config_validation as cv
from esphome import pins
from esphome.components import spi
from esphome.const import (
    CONF_ID,
    CONF_RESET_PIN,
    CONF_UPDATE_INTERVAL,
)

CODEOWNERS = ["@TheTechDane"]
DEPENDENCIES = ["spi"]
AUTO_LOAD = ["sensor", "binary_sensor", "text_sensor"]

CONF_W5500_WAN_MONITOR_ID = "w5500_wan_monitor_id"
CONF_PRIMARY_TARGET = "primary_target"
CONF_SECONDARY_TARGET = "secondary_target"
CONF_DNS_QUERY_HOST = "dns_query_host"
CONF_HTTP_CHECK_HOST = "http_check_host"
CONF_HTTP_CHECK_PATH = "http_check_path"
CONF_HTTP_CHECK_PORT = "http_check_port"
CONF_ROLLING_WINDOW = "rolling_window"
CONF_PING_TIMEOUT = "ping_timeout"
CONF_STATIC_IP = "static_ip"
CONF_STATIC_GATEWAY = "static_gateway"
CONF_STATIC_SUBNET = "static_subnet"
CONF_STATIC_DNS = "static_dns"

w5500_wan_monitor_ns = cg.esphome_ns.namespace("w5500_wan_monitor")
W5500WanMonitor = w5500_wan_monitor_ns.class_(
    "W5500WanMonitor", cg.Component, spi.SPIDevice
)


def _validate_ipv4(value):
    value = cv.string(value)
    parts = value.split(".")
    if len(parts) != 4:
        raise cv.Invalid(f"Invalid IPv4 address: {value}")
    for p in parts:
        try:
            n = int(p)
        except ValueError as err:
            raise cv.Invalid(f"Invalid IPv4 octet '{p}' in {value}") from err
        if n < 0 or n > 255:
            raise cv.Invalid(f"IPv4 octet out of range in {value}")
    return value


def _validate_static_config(config):
    has_static = any(
        k in config
        for k in (CONF_STATIC_IP, CONF_STATIC_GATEWAY, CONF_STATIC_SUBNET)
    )
    if has_static:
        for req in (CONF_STATIC_IP, CONF_STATIC_GATEWAY, CONF_STATIC_SUBNET):
            if req not in config:
                raise cv.Invalid(
                    f"'{req}' is required when using static IP configuration"
                )
    return config


CONFIG_SCHEMA = cv.All(
    cv.Schema(
        {
            cv.GenerateID(): cv.declare_id(W5500WanMonitor),
            cv.Optional(CONF_RESET_PIN): pins.gpio_output_pin_schema,
            cv.Optional(
                CONF_UPDATE_INTERVAL, default="30s"
            ): cv.positive_time_period_milliseconds,
            cv.Optional(CONF_PRIMARY_TARGET, default="1.1.1.1"): _validate_ipv4,
            cv.Optional(CONF_SECONDARY_TARGET, default="8.8.8.8"): _validate_ipv4,
            cv.Optional(CONF_DNS_QUERY_HOST, default="cloudflare.com"): cv.string,
            cv.Optional(
                CONF_HTTP_CHECK_HOST, default="connectivitycheck.gstatic.com"
            ): cv.string,
            cv.Optional(CONF_HTTP_CHECK_PATH, default="/generate_204"): cv.string,
            cv.Optional(CONF_HTTP_CHECK_PORT, default=80): cv.port,
            cv.Optional(CONF_ROLLING_WINDOW, default=20): cv.int_range(
                min=5, max=100
            ),
            cv.Optional(
                CONF_PING_TIMEOUT, default="2000ms"
            ): cv.positive_time_period_milliseconds,
            cv.Optional(CONF_STATIC_IP): _validate_ipv4,
            cv.Optional(CONF_STATIC_GATEWAY): _validate_ipv4,
            cv.Optional(CONF_STATIC_SUBNET): _validate_ipv4,
            cv.Optional(CONF_STATIC_DNS, default="1.1.1.1"): _validate_ipv4,
        }
    )
    .extend(cv.COMPONENT_SCHEMA)
    .extend(spi.spi_device_schema(cs_pin_required=True)),
    _validate_static_config,
)


def _ip_to_bytes(ip_str):
    return [int(p) for p in ip_str.split(".")]


async def to_code(config):
    var = cg.new_Pvariable(config[CONF_ID])
    await cg.register_component(var, config)
    await spi.register_spi_device(var, config)

    if CONF_RESET_PIN in config:
        reset_pin = await cg.gpio_pin_expression(config[CONF_RESET_PIN])
        cg.add(var.set_reset_pin(reset_pin))

    cg.add(var.set_update_interval_ms(config[CONF_UPDATE_INTERVAL]))
    cg.add(var.set_ping_timeout_ms(config[CONF_PING_TIMEOUT]))
    cg.add(var.set_rolling_window(config[CONF_ROLLING_WINDOW]))

    p_ip = _ip_to_bytes(config[CONF_PRIMARY_TARGET])
    cg.add(var.set_primary_target(p_ip[0], p_ip[1], p_ip[2], p_ip[3]))

    s_ip = _ip_to_bytes(config[CONF_SECONDARY_TARGET])
    cg.add(var.set_secondary_target(s_ip[0], s_ip[1], s_ip[2], s_ip[3]))

    cg.add(var.set_dns_query_host(config[CONF_DNS_QUERY_HOST]))
    cg.add(var.set_http_check_host(config[CONF_HTTP_CHECK_HOST]))
    cg.add(var.set_http_check_path(config[CONF_HTTP_CHECK_PATH]))
    cg.add(var.set_http_check_port(config[CONF_HTTP_CHECK_PORT]))

    if CONF_STATIC_IP in config:
        ip = _ip_to_bytes(config[CONF_STATIC_IP])
        gw = _ip_to_bytes(config[CONF_STATIC_GATEWAY])
        sn = _ip_to_bytes(config[CONF_STATIC_SUBNET])
        dns = _ip_to_bytes(config[CONF_STATIC_DNS])
        cg.add(
            var.set_static_network(
                ip[0], ip[1], ip[2], ip[3],
                gw[0], gw[1], gw[2], gw[3],
                sn[0], sn[1], sn[2], sn[3],
                dns[0], dns[1], dns[2], dns[3],
            )
        )

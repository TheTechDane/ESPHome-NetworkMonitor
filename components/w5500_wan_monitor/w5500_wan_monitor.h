#pragma once

#include <array>
#include <cstdint>
#include <string>
#include <vector>

#include "esphome/core/component.h"
#include "esphome/core/hal.h"
#include "esphome/components/spi/spi.h"
#include "esphome/components/sensor/sensor.h"
#include "esphome/components/binary_sensor/binary_sensor.h"
#include "esphome/components/text_sensor/text_sensor.h"

namespace esphome {
namespace w5500_wan_monitor {

struct RollingWindow {
  std::vector<uint8_t> samples;
  size_t capacity{20};
  size_t index{0};
  size_t count{0};

  void configure(size_t cap) {
    capacity = cap > 0 ? cap : 20;
    samples.assign(capacity, 0);
    index = 0;
    count = 0;
  }

  void push(bool success) {
    if (samples.empty()) configure(capacity);
    samples[index] = success ? 1 : 0;
    index = (index + 1) % capacity;
    if (count < capacity) count++;
  }

  float loss_percent() const {
    if (count == 0) return 0.0f;
    size_t lost = 0;
    for (size_t i = 0; i < count; i++) {
      if (samples[i] == 0) lost++;
    }
    return (100.0f * static_cast<float>(lost)) / static_cast<float>(count);
  }
};

class W5500WanMonitor
    : public Component,
      public spi::SPIDevice<spi::BIT_ORDER_MSB_FIRST,
                            spi::CLOCK_POLARITY_LOW,
                            spi::CLOCK_PHASE_LEADING,
                            spi::DATA_RATE_8MHZ> {
 public:
  void setup() override;
  void loop() override;
  void dump_config() override;
  float get_setup_priority() const override { return setup_priority::LATE; }

  // Configuration setters
  void set_reset_pin(GPIOPin *pin) { this->reset_pin_ = pin; }
  void set_update_interval_ms(uint32_t ms) { this->update_interval_ms_ = ms; }
  void set_ping_timeout_ms(uint32_t ms) { this->ping_timeout_ms_ = ms; }
  void set_rolling_window(size_t window) { this->rolling_window_size_ = window; }
  void set_primary_target(uint8_t a, uint8_t b, uint8_t c, uint8_t d) {
    this->primary_target_ = {a, b, c, d};
  }
  void set_secondary_target(uint8_t a, uint8_t b, uint8_t c, uint8_t d) {
    this->secondary_target_ = {a, b, c, d};
  }
  void set_dns_query_host(const std::string &host) { this->dns_query_host_ = host; }
  void set_http_check_host(const std::string &host) { this->http_check_host_ = host; }
  void set_http_check_path(const std::string &path) { this->http_check_path_ = path; }
  void set_http_check_port(uint16_t port) { this->http_check_port_ = port; }
  void set_static_network(uint8_t ip0, uint8_t ip1, uint8_t ip2, uint8_t ip3,
                          uint8_t gw0, uint8_t gw1, uint8_t gw2, uint8_t gw3,
                          uint8_t sn0, uint8_t sn1, uint8_t sn2, uint8_t sn3,
                          uint8_t d0, uint8_t d1, uint8_t d2, uint8_t d3) {
    this->use_static_ip_ = true;
    this->static_ip_ = {ip0, ip1, ip2, ip3};
    this->static_gw_ = {gw0, gw1, gw2, gw3};
    this->static_subnet_ = {sn0, sn1, sn2, sn3};
    this->static_dns_ = {d0, d1, d2, d3};
  }

  // Sensor setters
  void set_gateway_ping_sensor(sensor::Sensor *s) { this->gateway_ping_sensor_ = s; }
  void set_gateway_packet_loss_sensor(sensor::Sensor *s) { this->gateway_loss_sensor_ = s; }
  void set_primary_ping_sensor(sensor::Sensor *s) { this->primary_ping_sensor_ = s; }
  void set_primary_jitter_sensor(sensor::Sensor *s) { this->primary_jitter_sensor_ = s; }
  void set_primary_packet_loss_sensor(sensor::Sensor *s) { this->primary_loss_sensor_ = s; }
  void set_secondary_ping_sensor(sensor::Sensor *s) { this->secondary_ping_sensor_ = s; }
  void set_secondary_packet_loss_sensor(sensor::Sensor *s) { this->secondary_loss_sensor_ = s; }
  void set_dns_latency_sensor(sensor::Sensor *s) { this->dns_latency_sensor_ = s; }
  void set_http_latency_sensor(sensor::Sensor *s) { this->http_latency_sensor_ = s; }
  void set_outage_count_sensor(sensor::Sensor *s) { this->outage_count_sensor_ = s; }
  void set_last_outage_duration_sensor(sensor::Sensor *s) { this->last_outage_duration_sensor_ = s; }
  void set_total_downtime_sensor(sensor::Sensor *s) { this->total_downtime_sensor_ = s; }
  void set_uptime_percent_sensor(sensor::Sensor *s) { this->uptime_percent_sensor_ = s; }

  // Binary sensor setters
  void set_ethernet_link_sensor(binary_sensor::BinarySensor *s) { this->ethernet_link_sensor_ = s; }
  void set_wan_online_sensor(binary_sensor::BinarySensor *s) { this->wan_online_sensor_ = s; }
  void set_dns_ok_sensor(binary_sensor::BinarySensor *s) { this->dns_ok_sensor_ = s; }
  void set_http_ok_sensor(binary_sensor::BinarySensor *s) { this->http_ok_sensor_ = s; }

  // Text sensor setters
  void set_link_info_sensor(text_sensor::TextSensor *s) { this->link_info_sensor_ = s; }
  void set_wan_ip_sensor(text_sensor::TextSensor *s) { this->wan_ip_sensor_ = s; }
  void set_gateway_ip_sensor(text_sensor::TextSensor *s) { this->gateway_ip_sensor_ = s; }
  void set_dns_server_sensor(text_sensor::TextSensor *s) { this->dns_server_sensor_ = s; }
  void set_status_summary_sensor(text_sensor::TextSensor *s) { this->status_summary_sensor_ = s; }

  // Convenience status getters for YAML lambdas (e.g., onboard LED)
  bool is_link_up() const { return this->link_up_; }
  bool is_wan_online() const { return this->wan_online_; }
  bool is_degraded() const { return this->degraded_; }

 protected:
  enum class State : uint8_t {
    INIT_CHIP,
    WAIT_LINK,
    DHCP_DISCOVER,
    DHCP_WAIT_OFFER,
    DHCP_REQUEST,
    DHCP_WAIT_ACK,
    IDLE,
    PING_GATEWAY_SEND,
    PING_GATEWAY_WAIT,
    PING_PRIMARY_SEND,
    PING_PRIMARY_WAIT,
    PING_SECONDARY_SEND,
    PING_SECONDARY_WAIT,
    DNS_SEND,
    DNS_WAIT,
    HTTP_RESOLVE_SEND,
    HTTP_RESOLVE_WAIT,
    HTTP_CONNECT,
    HTTP_WAIT_CONNECT,
    HTTP_WAIT_RESPONSE,
    PUBLISH_CYCLE,
  };

  // Dedicated W5500 hardware sockets
  static constexpr uint8_t SOCK_DHCP = 0;
  static constexpr uint8_t SOCK_PING = 1;
  static constexpr uint8_t SOCK_DNS = 2;
  static constexpr uint8_t SOCK_HTTP = 3;

  // Low-level W5500 SPI register helpers
  void w5500_write_(uint16_t addr, uint8_t bsb, const uint8_t *data, size_t len);
  void w5500_read_(uint16_t addr, uint8_t bsb, uint8_t *data, size_t len);
  void w5500_write_u8_(uint16_t addr, uint8_t bsb, uint8_t val);
  uint8_t w5500_read_u8_(uint16_t addr, uint8_t bsb);
  void w5500_write_u16_(uint16_t addr, uint8_t bsb, uint16_t val);
  uint16_t w5500_read_u16_(uint16_t addr, uint8_t bsb);

  static uint8_t sock_reg_bsb_(uint8_t s) { return static_cast<uint8_t>((s * 4) + 1); }
  static uint8_t sock_tx_bsb_(uint8_t s) { return static_cast<uint8_t>((s * 4) + 2); }
  static uint8_t sock_rx_bsb_(uint8_t s) { return static_cast<uint8_t>((s * 4) + 3); }

  bool init_w5500_chip_();
  void apply_network_config_(const std::array<uint8_t, 4> &ip,
                             const std::array<uint8_t, 4> &gw,
                             const std::array<uint8_t, 4> &subnet);
  void update_phy_status_(bool force_publish = false);

  // Socket helpers
  void sock_cmd_(uint8_t s, uint8_t cmd);
  void sock_close_(uint8_t s);
  bool sock_open_(uint8_t s, uint8_t mode, uint16_t port, uint8_t proto = 0);
  uint16_t sock_rx_available_(uint8_t s);
  void sock_read_rx_(uint8_t s, uint8_t *buf, size_t len);
  void sock_flush_rx_(uint8_t s);
  bool sock_send_data_(uint8_t s, const uint8_t *buf, size_t len);
  uint16_t next_ephemeral_port_();

  // DHCP helpers
  bool send_dhcp_packet_(uint8_t msg_type);
  bool poll_dhcp_reply_(uint8_t expected_msg_type);

  // ICMP Ping helpers
  static uint16_t ip_checksum_(const uint8_t *data, size_t len);
  bool send_icmp_echo_(const std::array<uint8_t, 4> &target);
  bool poll_icmp_reply_(const std::array<uint8_t, 4> &expected_target, float &rtt_ms);

  // DNS helpers
  bool send_dns_query_(const std::string &hostname);
  bool poll_dns_reply_(std::array<uint8_t, 4> &resolved_ip, float &rtt_ms);

  // HTTP helpers
  bool start_http_connect_();
  bool send_http_request_();

  // SLA / publishing helpers
  void update_sla_and_publish_();
  static std::string ip_to_str_(const std::array<uint8_t, 4> &ip);
  static bool is_zero_ip_(const std::array<uint8_t, 4> &ip);

  // Configuration
  GPIOPin *reset_pin_{nullptr};
  uint32_t update_interval_ms_{30000};
  uint32_t ping_timeout_ms_{2000};
  size_t rolling_window_size_{20};
  std::array<uint8_t, 4> primary_target_{1, 1, 1, 1};
  std::array<uint8_t, 4> secondary_target_{8, 8, 8, 8};
  std::string dns_query_host_{"cloudflare.com"};
  std::string http_check_host_{"connectivitycheck.gstatic.com"};
  std::string http_check_path_{"/generate_204"};
  uint16_t http_check_port_{80};

  bool use_static_ip_{false};
  std::array<uint8_t, 4> static_ip_{0, 0, 0, 0};
  std::array<uint8_t, 4> static_gw_{0, 0, 0, 0};
  std::array<uint8_t, 4> static_subnet_{255, 255, 255, 0};
  std::array<uint8_t, 4> static_dns_{1, 1, 1, 1};

  // Runtime state
  State state_{State::INIT_CHIP};
  bool chip_ready_{false};
  uint8_t chip_version_{0};
  std::array<uint8_t, 6> mac_{0x02, 0x57, 0x55, 0x00, 0x00, 0x01};
  std::array<uint8_t, 4> cur_ip_{0, 0, 0, 0};
  std::array<uint8_t, 4> cur_gw_{0, 0, 0, 0};
  std::array<uint8_t, 4> cur_subnet_{0, 0, 0, 0};
  std::array<uint8_t, 4> cur_dns_{1, 1, 1, 1};

  // DHCP runtime
  bool has_ip_{false};
  uint32_t dhcp_xid_{0x57550001};
  std::array<uint8_t, 4> dhcp_offered_ip_{0, 0, 0, 0};
  std::array<uint8_t, 4> dhcp_server_ip_{0, 0, 0, 0};
  std::array<uint8_t, 4> dhcp_offered_gw_{0, 0, 0, 0};
  std::array<uint8_t, 4> dhcp_offered_subnet_{255, 255, 255, 0};
  std::array<uint8_t, 4> dhcp_offered_dns_{1, 1, 1, 1};
  uint32_t dhcp_lease_sec_{3600};
  uint32_t dhcp_renew_at_ms_{0};

  // PHY status
  bool link_up_{false};
  uint8_t last_phycfgr_{0xFF};
  uint32_t last_phy_poll_ms_{0};

  // Probe timing & sequencing
  uint32_t state_start_ms_{0};
  uint32_t probe_start_us_{0};
  uint32_t last_cycle_ms_{0};
  uint16_t ephemeral_port_{49152};
  uint16_t icmp_seq_{1};
  uint16_t dns_txid_{0x1234};

  // Cached HTTP host IP
  std::array<uint8_t, 4> http_resolved_ip_{0, 0, 0, 0};
  uint32_t http_dns_cached_at_ms_{0};

  // Per-cycle results
  bool gw_ok_{false};
  float gw_rtt_ms_{NAN};
  bool primary_ok_{false};
  float primary_rtt_ms_{NAN};
  bool has_prev_primary_rtt_{false};
  float prev_primary_rtt_ms_{0.0f};
  float primary_jitter_ms_{NAN};
  bool secondary_ok_{false};
  float secondary_rtt_ms_{NAN};
  bool dns_ok_{false};
  float dns_rtt_ms_{NAN};
  bool http_ok_{false};
  float http_rtt_ms_{NAN};

  // Rolling windows & SLA counters
  RollingWindow gw_window_;
  RollingWindow primary_window_;
  RollingWindow secondary_window_;

  bool wan_online_{false};
  bool degraded_{false};
  bool ever_online_{false};
  bool in_outage_{false};
  uint32_t monitor_start_ms_{0};
  uint32_t outage_start_ms_{0};
  uint32_t outage_count_{0};
  uint32_t last_outage_duration_s_{0};
  uint32_t completed_downtime_s_{0};

  // Sensors
  sensor::Sensor *gateway_ping_sensor_{nullptr};
  sensor::Sensor *gateway_loss_sensor_{nullptr};
  sensor::Sensor *primary_ping_sensor_{nullptr};
  sensor::Sensor *primary_jitter_sensor_{nullptr};
  sensor::Sensor *primary_loss_sensor_{nullptr};
  sensor::Sensor *secondary_ping_sensor_{nullptr};
  sensor::Sensor *secondary_loss_sensor_{nullptr};
  sensor::Sensor *dns_latency_sensor_{nullptr};
  sensor::Sensor *http_latency_sensor_{nullptr};
  sensor::Sensor *outage_count_sensor_{nullptr};
  sensor::Sensor *last_outage_duration_sensor_{nullptr};
  sensor::Sensor *total_downtime_sensor_{nullptr};
  sensor::Sensor *uptime_percent_sensor_{nullptr};

  binary_sensor::BinarySensor *ethernet_link_sensor_{nullptr};
  binary_sensor::BinarySensor *wan_online_sensor_{nullptr};
  binary_sensor::BinarySensor *dns_ok_sensor_{nullptr};
  binary_sensor::BinarySensor *http_ok_sensor_{nullptr};

  text_sensor::TextSensor *link_info_sensor_{nullptr};
  text_sensor::TextSensor *wan_ip_sensor_{nullptr};
  text_sensor::TextSensor *gateway_ip_sensor_{nullptr};
  text_sensor::TextSensor *dns_server_sensor_{nullptr};
  text_sensor::TextSensor *status_summary_sensor_{nullptr};
};

}  // namespace w5500_wan_monitor
}  // namespace esphome

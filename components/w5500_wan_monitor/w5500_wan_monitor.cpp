#include "w5500_wan_monitor.h"

#include <algorithm>
#include <cinttypes>
#include <cmath>
#include <cstdio>
#include <cstring>

#include "esphome/core/helpers.h"
#include "esphome/core/log.h"

namespace esphome {
namespace w5500_wan_monitor {

static const char *const TAG = "w5500_wan_monitor";

// W5500 Common Register Block (BSB = 0x00)
static constexpr uint8_t BSB_COMMON = 0x00;
static constexpr uint16_t REG_MR = 0x0000;
static constexpr uint16_t REG_GAR = 0x0001;
static constexpr uint16_t REG_SUBR = 0x0005;
static constexpr uint16_t REG_SHAR = 0x0009;
static constexpr uint16_t REG_SIPR = 0x000F;
static constexpr uint16_t REG_RTR = 0x0019;
static constexpr uint16_t REG_RCR = 0x001B;
static constexpr uint16_t REG_PHYCFGR = 0x002E;
static constexpr uint16_t REG_VERSIONR = 0x0039;

// W5500 Socket Register Offsets
static constexpr uint16_t SN_MR = 0x0000;
static constexpr uint16_t SN_CR = 0x0001;
static constexpr uint16_t SN_IR = 0x0002;
static constexpr uint16_t SN_SR = 0x0003;
static constexpr uint16_t SN_PORT = 0x0004;
static constexpr uint16_t SN_DIPR = 0x000C;
static constexpr uint16_t SN_DPORT = 0x0010;
static constexpr uint16_t SN_PROTO = 0x0014;
static constexpr uint16_t SN_TX_WR = 0x0024;
static constexpr uint16_t SN_RX_RSR = 0x0026;
static constexpr uint16_t SN_RX_RD = 0x0028;

// Socket Modes (Sn_MR)
static constexpr uint8_t SN_MR_TCP = 0x01;
static constexpr uint8_t SN_MR_UDP = 0x02;
static constexpr uint8_t SN_MR_IPRAW = 0x03;

// Socket Commands (Sn_CR)
static constexpr uint8_t SN_CR_OPEN = 0x01;
static constexpr uint8_t SN_CR_CONNECT = 0x04;
static constexpr uint8_t SN_CR_DISCON = 0x08;
static constexpr uint8_t SN_CR_CLOSE = 0x10;
static constexpr uint8_t SN_CR_SEND = 0x20;
static constexpr uint8_t SN_CR_RECV = 0x40;

// Socket Status (Sn_SR)
static constexpr uint8_t SN_SR_CLOSED = 0x00;
static constexpr uint8_t SN_SR_INIT = 0x13;
static constexpr uint8_t SN_SR_ESTABLISHED = 0x17;
static constexpr uint8_t SN_SR_CLOSE_WAIT = 0x1C;
static constexpr uint8_t SN_SR_UDP = 0x22;
static constexpr uint8_t SN_SR_IPRAW = 0x32;

// Socket Interrupt bits (Sn_IR)
static constexpr uint8_t SN_IR_TIMEOUT = 0x08;

// Protocol constants
static constexpr uint8_t IPPROTO_ICMP = 1;
static constexpr uint16_t ICMP_ID = 0x5755;
static constexpr uint8_t DHCP_MSG_DISCOVER = 1;
static constexpr uint8_t DHCP_MSG_OFFER = 2;
static constexpr uint8_t DHCP_MSG_REQUEST = 3;
static constexpr uint8_t DHCP_MSG_ACK = 5;

void W5500WanMonitor::setup() {
  ESP_LOGCONFIG(TAG, "Setting up W5500 WAN Monitor...");

  this->gw_window_.configure(this->rolling_window_size_);
  this->primary_window_.configure(this->rolling_window_size_);
  this->secondary_window_.configure(this->rolling_window_size_);

  if (this->reset_pin_ != nullptr) {
    this->reset_pin_->setup();
    this->reset_pin_->digital_write(true);
  }

  this->spi_setup();

  // Derive a unique locally-administered MAC from the ESP32 eFuse MAC
  uint8_t base_mac[6] = {0};
  get_mac_address_raw(base_mac);
  for (size_t i = 0; i < 6; i++) {
    this->mac_[i] = base_mac[i];
  }
  this->mac_[0] = (this->mac_[0] | 0x02) & 0xFE;  // Locally administered, unicast
  this->mac_[5] ^= 0x55;                          // Distinct from Wi-Fi MAC

  this->dhcp_xid_ = (static_cast<uint32_t>(this->mac_[2]) << 24) |
                    (static_cast<uint32_t>(this->mac_[3]) << 16) |
                    (static_cast<uint32_t>(this->mac_[4]) << 8) |
                    static_cast<uint32_t>(this->mac_[5]);

  this->chip_ready_ = this->init_w5500_chip_();
  this->state_ = this->chip_ready_ ? State::WAIT_LINK : State::INIT_CHIP;
  this->state_start_ms_ = millis();

  if (this->chip_ready_) {
    this->update_phy_status_(true);
  } else {
    if (this->status_summary_sensor_ != nullptr) {
      this->status_summary_sensor_->publish_state("W5500 Init Failed");
    }
  }
}

void W5500WanMonitor::dump_config() {
  ESP_LOGCONFIG(TAG, "W5500 WAN Monitor:");
  LOG_SPI_DEVICE(this);
  LOG_PIN("  Reset Pin: ", this->reset_pin_);
  ESP_LOGCONFIG(TAG, "  W5500 Chip Version: 0x%02X (%s)", this->chip_version_,
                this->chip_ready_ ? "OK" : "NOT DETECTED");
  ESP_LOGCONFIG(TAG, "  MAC Address: %02X:%02X:%02X:%02X:%02X:%02X",
                this->mac_[0], this->mac_[1], this->mac_[2],
                this->mac_[3], this->mac_[4], this->mac_[5]);
  ESP_LOGCONFIG(TAG, "  IP Mode: %s", this->use_static_ip_ ? "Static" : "DHCP");
  ESP_LOGCONFIG(TAG, "  Update Interval: %" PRIu32 " ms", this->update_interval_ms_);
  ESP_LOGCONFIG(TAG, "  Primary Ping Target: %s", ip_to_str_(this->primary_target_).c_str());
  ESP_LOGCONFIG(TAG, "  Secondary Ping Target: %s", ip_to_str_(this->secondary_target_).c_str());
  ESP_LOGCONFIG(TAG, "  DNS Query Host: %s", this->dns_query_host_.c_str());
  ESP_LOGCONFIG(TAG, "  HTTP Check: http://%s:%u%s",
                this->http_check_host_.c_str(), this->http_check_port_,
                this->http_check_path_.c_str());
}

// ============================================================================
// Low-level W5500 SPI helpers
// ============================================================================

void W5500WanMonitor::w5500_write_(uint16_t addr, uint8_t bsb, const uint8_t *data, size_t len) {
  uint8_t hdr[3] = {
      static_cast<uint8_t>(addr >> 8),
      static_cast<uint8_t>(addr & 0xFF),
      static_cast<uint8_t>((bsb << 3) | 0x04),
  };
  this->enable();
  this->write_array(hdr, 3);
  if (len > 0 && data != nullptr) {
    this->write_array(data, len);
  }
  this->disable();
}

void W5500WanMonitor::w5500_read_(uint16_t addr, uint8_t bsb, uint8_t *data, size_t len) {
  uint8_t hdr[3] = {
      static_cast<uint8_t>(addr >> 8),
      static_cast<uint8_t>(addr & 0xFF),
      static_cast<uint8_t>(bsb << 3),
  };
  this->enable();
  this->write_array(hdr, 3);
  if (len > 0 && data != nullptr) {
    this->read_array(data, len);
  }
  this->disable();
}

void W5500WanMonitor::w5500_write_u8_(uint16_t addr, uint8_t bsb, uint8_t val) {
  this->w5500_write_(addr, bsb, &val, 1);
}

uint8_t W5500WanMonitor::w5500_read_u8_(uint16_t addr, uint8_t bsb) {
  uint8_t val = 0;
  this->w5500_read_(addr, bsb, &val, 1);
  return val;
}

void W5500WanMonitor::w5500_write_u16_(uint16_t addr, uint8_t bsb, uint16_t val) {
  uint8_t buf[2] = {static_cast<uint8_t>(val >> 8), static_cast<uint8_t>(val & 0xFF)};
  this->w5500_write_(addr, bsb, buf, 2);
}

uint16_t W5500WanMonitor::w5500_read_u16_(uint16_t addr, uint8_t bsb) {
  uint8_t buf[2] = {0, 0};
  this->w5500_read_(addr, bsb, buf, 2);
  return (static_cast<uint16_t>(buf[0]) << 8) | buf[1];
}

bool W5500WanMonitor::init_w5500_chip_() {
  if (this->reset_pin_ != nullptr) {
    this->reset_pin_->digital_write(false);
    delay(5);
    this->reset_pin_->digital_write(true);
    delay(50);
  }

  // Software reset
  this->w5500_write_u8_(REG_MR, BSB_COMMON, 0x80);
  delay(20);

  this->chip_version_ = this->w5500_read_u8_(REG_VERSIONR, BSB_COMMON);
  if (this->chip_version_ != 0x04) {
    ESP_LOGE(TAG, "W5500 not found! Expected VERSIONR=0x04, got 0x%02X. Check SPI wiring and 3.3V power.",
             this->chip_version_);
    return false;
  }

  // Write MAC address
  this->w5500_write_(REG_SHAR, BSB_COMMON, this->mac_.data(), 6);

  // Set retry timeout = 200ms (2000 * 100us), retry count = 4 for snappy failure detection
  this->w5500_write_u16_(REG_RTR, BSB_COMMON, 2000);
  this->w5500_write_u8_(REG_RCR, BSB_COMMON, 4);

  if (this->use_static_ip_) {
    this->cur_dns_ = this->static_dns_;
    this->apply_network_config_(this->static_ip_, this->static_gw_, this->static_subnet_);
    this->has_ip_ = true;
  } else {
    std::array<uint8_t, 4> zero = {0, 0, 0, 0};
    this->apply_network_config_(zero, zero, zero);
    this->has_ip_ = false;
  }

  ESP_LOGI(TAG, "W5500 initialized (VERSIONR=0x04)");
  return true;
}

void W5500WanMonitor::apply_network_config_(const std::array<uint8_t, 4> &ip,
                                            const std::array<uint8_t, 4> &gw,
                                            const std::array<uint8_t, 4> &subnet) {
  this->cur_ip_ = ip;
  this->cur_gw_ = gw;
  this->cur_subnet_ = subnet;

  this->w5500_write_(REG_SIPR, BSB_COMMON, ip.data(), 4);
  this->w5500_write_(REG_GAR, BSB_COMMON, gw.data(), 4);
  this->w5500_write_(REG_SUBR, BSB_COMMON, subnet.data(), 4);

  if (!is_zero_ip_(ip)) {
    if (this->wan_ip_sensor_ != nullptr) this->wan_ip_sensor_->publish_state(ip_to_str_(ip));
    if (this->gateway_ip_sensor_ != nullptr) this->gateway_ip_sensor_->publish_state(ip_to_str_(gw));
    if (this->dns_server_sensor_ != nullptr) this->dns_server_sensor_->publish_state(ip_to_str_(this->cur_dns_));
  }
}

void W5500WanMonitor::update_phy_status_(bool force_publish) {
  uint8_t phy = this->w5500_read_u8_(REG_PHYCFGR, BSB_COMMON);
  bool up = (phy & 0x01) != 0;
  bool speed_100 = (phy & 0x02) != 0;
  bool full_duplex = (phy & 0x04) != 0;

  if (!force_publish && phy == this->last_phycfgr_) {
    return;
  }
  this->last_phycfgr_ = phy;
  bool prev_up = this->link_up_;
  this->link_up_ = up;

  if (this->ethernet_link_sensor_ != nullptr) {
    this->ethernet_link_sensor_->publish_state(up);
  }
  if (this->link_info_sensor_ != nullptr) {
    if (up) {
      std::string info = std::string(speed_100 ? "100Mbps " : "10Mbps ") +
                         (full_duplex ? "Full-Duplex" : "Half-Duplex");
      this->link_info_sensor_->publish_state(info);
    } else {
      this->link_info_sensor_->publish_state("Link Down");
    }
  }

  if (up && !prev_up) {
    ESP_LOGI(TAG, "Ethernet PHY Link UP (%s %s)",
             speed_100 ? "100Mbps" : "10Mbps",
             full_duplex ? "Full-Duplex" : "Half-Duplex");
  } else if (!up && prev_up) {
    ESP_LOGW(TAG, "Ethernet PHY Link DOWN!");
  }
}

// ============================================================================
// Socket helpers
// ============================================================================

void W5500WanMonitor::sock_cmd_(uint8_t s, uint8_t cmd) {
  uint8_t bsb = sock_reg_bsb_(s);
  this->w5500_write_u8_(SN_CR, bsb, cmd);
  for (int i = 0; i < 1000; i++) {
    if (this->w5500_read_u8_(SN_CR, bsb) == 0) break;
  }
}

void W5500WanMonitor::sock_close_(uint8_t s) {
  uint8_t bsb = sock_reg_bsb_(s);
  this->sock_cmd_(s, SN_CR_CLOSE);
  this->w5500_write_u8_(SN_IR, bsb, 0xFF);
}

bool W5500WanMonitor::sock_open_(uint8_t s, uint8_t mode, uint16_t port, uint8_t proto) {
  this->sock_close_(s);
  uint8_t bsb = sock_reg_bsb_(s);
  this->w5500_write_u8_(SN_MR, bsb, mode);
  if (mode == SN_MR_IPRAW) {
    this->w5500_write_u8_(SN_PROTO, bsb, proto);
  }
  if (port != 0) {
    this->w5500_write_u16_(SN_PORT, bsb, port);
  }
  this->w5500_write_u8_(SN_IR, bsb, 0xFF);
  this->sock_cmd_(s, SN_CR_OPEN);

  uint8_t sr = this->w5500_read_u8_(SN_SR, bsb);
  if (mode == SN_MR_TCP) return sr == SN_SR_INIT;
  if (mode == SN_MR_UDP) return sr == SN_SR_UDP;
  if (mode == SN_MR_IPRAW) return sr == SN_SR_IPRAW;
  return false;
}

uint16_t W5500WanMonitor::sock_rx_available_(uint8_t s) {
  uint8_t bsb = sock_reg_bsb_(s);
  uint16_t v1 = this->w5500_read_u16_(SN_RX_RSR, bsb);
  uint16_t v2 = this->w5500_read_u16_(SN_RX_RSR, bsb);
  return (v1 == v2) ? v1 : this->w5500_read_u16_(SN_RX_RSR, bsb);
}

void W5500WanMonitor::sock_read_rx_(uint8_t s, uint8_t *buf, size_t len) {
  if (len == 0) return;
  uint8_t reg_bsb = sock_reg_bsb_(s);
  uint16_t rd_ptr = this->w5500_read_u16_(SN_RX_RD, reg_bsb);
  this->w5500_read_(rd_ptr, sock_rx_bsb_(s), buf, len);
  rd_ptr = static_cast<uint16_t>(rd_ptr + len);
  this->w5500_write_u16_(SN_RX_RD, reg_bsb, rd_ptr);
  this->sock_cmd_(s, SN_CR_RECV);
}

void W5500WanMonitor::sock_flush_rx_(uint8_t s) {
  uint16_t avail = this->sock_rx_available_(s);
  if (avail == 0) return;
  uint8_t reg_bsb = sock_reg_bsb_(s);
  uint16_t rd_ptr = this->w5500_read_u16_(SN_RX_RD, reg_bsb);
  rd_ptr = static_cast<uint16_t>(rd_ptr + avail);
  this->w5500_write_u16_(SN_RX_RD, reg_bsb, rd_ptr);
  this->sock_cmd_(s, SN_CR_RECV);
}

bool W5500WanMonitor::sock_send_data_(uint8_t s, const uint8_t *buf, size_t len) {
  uint8_t reg_bsb = sock_reg_bsb_(s);
  uint16_t wr_ptr = this->w5500_read_u16_(SN_TX_WR, reg_bsb);
  this->w5500_write_(wr_ptr, sock_tx_bsb_(s), buf, len);
  wr_ptr = static_cast<uint16_t>(wr_ptr + len);
  this->w5500_write_u16_(SN_TX_WR, reg_bsb, wr_ptr);
  this->w5500_write_u8_(SN_IR, reg_bsb, 0x1F);
  this->sock_cmd_(s, SN_CR_SEND);
  return true;
}

uint16_t W5500WanMonitor::next_ephemeral_port_() {
  this->ephemeral_port_++;
  if (this->ephemeral_port_ < 49152) {
    this->ephemeral_port_ = 49152;
  }
  return this->ephemeral_port_;
}

// ============================================================================
// DHCP Client (RFC 2131)
// ============================================================================

bool W5500WanMonitor::send_dhcp_packet_(uint8_t msg_type) {
  if (!this->sock_open_(SOCK_DHCP, SN_MR_UDP, 68)) {
    ESP_LOGW(TAG, "Failed to open DHCP UDP socket");
    return false;
  }

  uint8_t pkt[300];
  std::memset(pkt, 0, sizeof(pkt));

  pkt[0] = 1;  // BOOTREQUEST
  pkt[1] = 1;  // Ethernet
  pkt[2] = 6;  // MAC len
  pkt[3] = 0;  // Hops
  pkt[4] = static_cast<uint8_t>(this->dhcp_xid_ >> 24);
  pkt[5] = static_cast<uint8_t>(this->dhcp_xid_ >> 16);
  pkt[6] = static_cast<uint8_t>(this->dhcp_xid_ >> 8);
  pkt[7] = static_cast<uint8_t>(this->dhcp_xid_ & 0xFF);
  pkt[10] = 0x80;  // Broadcast flag so router replies reach us before IP is assigned
  std::memcpy(&pkt[28], this->mac_.data(), 6);

  // Magic cookie: 99.130.83.99
  pkt[236] = 99;
  pkt[237] = 130;
  pkt[238] = 83;
  pkt[239] = 99;

  size_t pos = 240;
  // Option 53: DHCP Message Type
  pkt[pos++] = 53;
  pkt[pos++] = 1;
  pkt[pos++] = msg_type;

  // Option 61: Client Identifier
  pkt[pos++] = 61;
  pkt[pos++] = 7;
  pkt[pos++] = 1;
  std::memcpy(&pkt[pos], this->mac_.data(), 6);
  pos += 6;

  // Option 12: Hostname ("wan-monitor")
  const char *hostname = "wan-monitor";
  size_t hlen = std::strlen(hostname);
  pkt[pos++] = 12;
  pkt[pos++] = static_cast<uint8_t>(hlen);
  std::memcpy(&pkt[pos], hostname, hlen);
  pos += hlen;

  if (msg_type == DHCP_MSG_REQUEST) {
    // Option 50: Requested IP
    pkt[pos++] = 50;
    pkt[pos++] = 4;
    std::memcpy(&pkt[pos], this->dhcp_offered_ip_.data(), 4);
    pos += 4;

    // Option 54: Server Identifier
    pkt[pos++] = 54;
    pkt[pos++] = 4;
    std::memcpy(&pkt[pos], this->dhcp_server_ip_.data(), 4);
    pos += 4;
  }

  // Option 55: Parameter Request List (Subnet, Router, DNS, Lease Time)
  pkt[pos++] = 55;
  pkt[pos++] = 4;
  pkt[pos++] = 1;   // Subnet mask
  pkt[pos++] = 3;   // Router / Gateway
  pkt[pos++] = 6;   // DNS servers
  pkt[pos++] = 51;  // Lease time

  // End Option
  pkt[pos++] = 255;

  uint8_t bcast[4] = {255, 255, 255, 255};
  uint8_t bsb = sock_reg_bsb_(SOCK_DHCP);
  this->w5500_write_(SN_DIPR, bsb, bcast, 4);
  this->w5500_write_u16_(SN_DPORT, bsb, 67);

  return this->sock_send_data_(SOCK_DHCP, pkt, pos);
}

bool W5500WanMonitor::poll_dhcp_reply_(uint8_t expected_msg_type) {
  uint16_t avail = this->sock_rx_available_(SOCK_DHCP);
  if (avail < 8) return false;

  uint8_t udp_hdr[8];
  this->sock_read_rx_(SOCK_DHCP, udp_hdr, 8);
  uint16_t data_len = (static_cast<uint16_t>(udp_hdr[6]) << 8) | udp_hdr[7];
  if (data_len < 240 || data_len > 600) {
    this->sock_flush_rx_(SOCK_DHCP);
    return false;
  }

  std::vector<uint8_t> pkt(data_len);
  this->sock_read_rx_(SOCK_DHCP, pkt.data(), data_len);

  if (pkt[0] != 2) return false;  // Must be BOOTREPLY
  uint32_t rx_xid = (static_cast<uint32_t>(pkt[4]) << 24) |
                    (static_cast<uint32_t>(pkt[5]) << 16) |
                    (static_cast<uint32_t>(pkt[6]) << 8) |
                    static_cast<uint32_t>(pkt[7]);
  if (rx_xid != this->dhcp_xid_) return false;
  if (pkt[236] != 99 || pkt[237] != 130 || pkt[238] != 83 || pkt[239] != 99) return false;

  uint8_t msg_type = 0;
  std::array<uint8_t, 4> server_id = {udp_hdr[0], udp_hdr[1], udp_hdr[2], udp_hdr[3]};
  std::array<uint8_t, 4> subnet = {255, 255, 255, 0};
  std::array<uint8_t, 4> gw = {0, 0, 0, 0};
  std::array<uint8_t, 4> dns = {1, 1, 1, 1};
  uint32_t lease = 3600;

  size_t pos = 240;
  while (pos < data_len) {
    uint8_t opt = pkt[pos++];
    if (opt == 0) continue;    // Pad
    if (opt == 255) break;     // End
    if (pos >= data_len) break;
    uint8_t olen = pkt[pos++];
    if (pos + olen > data_len) break;

    if (opt == 53 && olen >= 1) {
      msg_type = pkt[pos];
    } else if (opt == 54 && olen >= 4) {
      std::memcpy(server_id.data(), &pkt[pos], 4);
    } else if (opt == 1 && olen >= 4) {
      std::memcpy(subnet.data(), &pkt[pos], 4);
    } else if (opt == 3 && olen >= 4) {
      std::memcpy(gw.data(), &pkt[pos], 4);
    } else if (opt == 6 && olen >= 4) {
      std::memcpy(dns.data(), &pkt[pos], 4);
    } else if (opt == 51 && olen >= 4) {
      lease = (static_cast<uint32_t>(pkt[pos]) << 24) |
              (static_cast<uint32_t>(pkt[pos + 1]) << 16) |
              (static_cast<uint32_t>(pkt[pos + 2]) << 8) |
              static_cast<uint32_t>(pkt[pos + 3]);
    }
    pos += olen;
  }

  if (msg_type != expected_msg_type) return false;

  std::memcpy(this->dhcp_offered_ip_.data(), &pkt[16], 4);
  this->dhcp_server_ip_ = server_id;
  this->dhcp_offered_subnet_ = subnet;
  this->dhcp_offered_gw_ = gw;
  this->dhcp_offered_dns_ = dns;
  this->dhcp_lease_sec_ = lease;
  return true;
}

// ============================================================================
// ICMP Ping over W5500 IPRAW Socket
// ============================================================================

uint16_t W5500WanMonitor::ip_checksum_(const uint8_t *data, size_t len) {
  uint32_t sum = 0;
  for (size_t i = 0; i + 1 < len; i += 2) {
    sum += (static_cast<uint16_t>(data[i]) << 8) | data[i + 1];
  }
  if (len & 1) {
    sum += static_cast<uint16_t>(data[len - 1]) << 8;
  }
  while (sum >> 16) {
    sum = (sum & 0xFFFF) + (sum >> 16);
  }
  return static_cast<uint16_t>(~sum);
}

bool W5500WanMonitor::send_icmp_echo_(const std::array<uint8_t, 4> &target) {
  if (is_zero_ip_(target)) return false;
  if (!this->sock_open_(SOCK_PING, SN_MR_IPRAW, 0, IPPROTO_ICMP)) {
    return false;
  }

  this->icmp_seq_++;
  uint8_t pkt[24];
  pkt[0] = 8;  // Echo Request
  pkt[1] = 0;  // Code 0
  pkt[2] = 0;  // Checksum hi
  pkt[3] = 0;  // Checksum lo
  pkt[4] = static_cast<uint8_t>(ICMP_ID >> 8);
  pkt[5] = static_cast<uint8_t>(ICMP_ID & 0xFF);
  pkt[6] = static_cast<uint8_t>(this->icmp_seq_ >> 8);
  pkt[7] = static_cast<uint8_t>(this->icmp_seq_ & 0xFF);
  for (size_t i = 8; i < sizeof(pkt); i++) {
    pkt[i] = static_cast<uint8_t>('A' + (i - 8));
  }

  uint16_t csum = ip_checksum_(pkt, sizeof(pkt));
  pkt[2] = static_cast<uint8_t>(csum >> 8);
  pkt[3] = static_cast<uint8_t>(csum & 0xFF);

  uint8_t bsb = sock_reg_bsb_(SOCK_PING);
  this->w5500_write_(SN_DIPR, bsb, target.data(), 4);
  this->probe_start_us_ = micros();
  return this->sock_send_data_(SOCK_PING, pkt, sizeof(pkt));
}

bool W5500WanMonitor::poll_icmp_reply_(const std::array<uint8_t, 4> &expected_target, float &rtt_ms) {
  uint16_t avail = this->sock_rx_available_(SOCK_PING);
  if (avail < 6) return false;

  // W5500 IPRAW prepends 6-byte header: [PeerIP(4), DataLen(2)]
  uint8_t hdr[6];
  this->sock_read_rx_(SOCK_PING, hdr, 6);
  uint16_t dlen = (static_cast<uint16_t>(hdr[4]) << 8) | hdr[5];
  if (dlen < 8 || dlen > 256) {
    this->sock_flush_rx_(SOCK_PING);
    return false;
  }

  std::vector<uint8_t> buf(dlen);
  this->sock_read_rx_(SOCK_PING, buf.data(), dlen);

  bool ip_match = (hdr[0] == expected_target[0] && hdr[1] == expected_target[1] &&
                   hdr[2] == expected_target[2] && hdr[3] == expected_target[3]);
  uint16_t rx_id = (static_cast<uint16_t>(buf[4]) << 8) | buf[5];
  uint16_t rx_seq = (static_cast<uint16_t>(buf[6]) << 8) | buf[7];

  if (ip_match && buf[0] == 0 && buf[1] == 0 && rx_id == ICMP_ID && rx_seq == this->icmp_seq_) {
    uint32_t elapsed_us = micros() - this->probe_start_us_;
    rtt_ms = static_cast<float>(elapsed_us) / 1000.0f;
    return true;
  }
  return false;
}

// ============================================================================
// DNS A-Record Client over UDP Socket
// ============================================================================

bool W5500WanMonitor::send_dns_query_(const std::string &hostname) {
  if (is_zero_ip_(this->cur_dns_)) return false;
  if (!this->sock_open_(SOCK_DNS, SN_MR_UDP, this->next_ephemeral_port_())) {
    return false;
  }

  this->dns_txid_++;
  uint8_t pkt[160];
  std::memset(pkt, 0, sizeof(pkt));

  pkt[0] = static_cast<uint8_t>(this->dns_txid_ >> 8);
  pkt[1] = static_cast<uint8_t>(this->dns_txid_ & 0xFF);
  pkt[2] = 0x01;  // Standard query, Recursion Desired (RD=1)
  pkt[3] = 0x00;
  pkt[5] = 0x01;  // QDCOUNT = 1

  size_t pos = 12;
  size_t start = 0;
  while (start < hostname.size() && pos < sizeof(pkt) - 8) {
    size_t dot = hostname.find('.', start);
    if (dot == std::string::npos) dot = hostname.size();
    size_t label_len = dot - start;
    if (label_len == 0 || label_len > 63 || pos + 1 + label_len >= sizeof(pkt) - 6) break;
    pkt[pos++] = static_cast<uint8_t>(label_len);
    std::memcpy(&pkt[pos], hostname.data() + start, label_len);
    pos += label_len;
    start = dot + 1;
  }
  pkt[pos++] = 0x00;  // End of QNAME
  pkt[pos++] = 0x00;
  pkt[pos++] = 0x01;  // QTYPE = A
  pkt[pos++] = 0x00;
  pkt[pos++] = 0x01;  // QCLASS = IN

  uint8_t bsb = sock_reg_bsb_(SOCK_DNS);
  this->w5500_write_(SN_DIPR, bsb, this->cur_dns_.data(), 4);
  this->w5500_write_u16_(SN_DPORT, bsb, 53);

  this->probe_start_us_ = micros();
  return this->sock_send_data_(SOCK_DNS, pkt, pos);
}

bool W5500WanMonitor::poll_dns_reply_(std::array<uint8_t, 4> &resolved_ip, float &rtt_ms) {
  uint16_t avail = this->sock_rx_available_(SOCK_DNS);
  if (avail < 8) return false;

  uint8_t udp_hdr[8];
  this->sock_read_rx_(SOCK_DNS, udp_hdr, 8);
  uint16_t dlen = (static_cast<uint16_t>(udp_hdr[6]) << 8) | udp_hdr[7];
  if (dlen < 12 || dlen > 512) {
    this->sock_flush_rx_(SOCK_DNS);
    return false;
  }

  std::vector<uint8_t> buf(dlen);
  this->sock_read_rx_(SOCK_DNS, buf.data(), dlen);

  uint16_t txid = (static_cast<uint16_t>(buf[0]) << 8) | buf[1];
  uint8_t flags1 = buf[2];
  uint8_t flags2 = buf[3];
  uint16_t qdcount = (static_cast<uint16_t>(buf[4]) << 8) | buf[5];
  uint16_t ancount = (static_cast<uint16_t>(buf[6]) << 8) | buf[7];

  if (txid != this->dns_txid_ || (flags1 & 0x80) == 0 || (flags2 & 0x0F) != 0 || ancount == 0) {
    return false;
  }

  // Skip Question section
  size_t pos = 12;
  for (uint16_t q = 0; q < qdcount && pos < dlen; q++) {
    while (pos < dlen) {
      uint8_t len = buf[pos];
      if (len == 0) {
        pos++;
        break;
      }
      if ((len & 0xC0) == 0xC0) {
        pos += 2;
        break;
      }
      pos += 1 + len;
    }
    pos += 4;  // QTYPE + QCLASS
  }

  // Parse Answer section for first IPv4 A record
  for (uint16_t a = 0; a < ancount && pos + 12 <= dlen; a++) {
    while (pos < dlen) {
      uint8_t len = buf[pos];
      if (len == 0) {
        pos++;
        break;
      }
      if ((len & 0xC0) == 0xC0) {
        pos += 2;
        break;
      }
      pos += 1 + len;
    }
    if (pos + 10 > dlen) break;
    uint16_t rtype = (static_cast<uint16_t>(buf[pos]) << 8) | buf[pos + 1];
    uint16_t rdlen = (static_cast<uint16_t>(buf[pos + 8]) << 8) | buf[pos + 9];
    pos += 10;
    if (pos + rdlen > dlen) break;

    if (rtype == 1 && rdlen == 4) {
      resolved_ip = {buf[pos], buf[pos + 1], buf[pos + 2], buf[pos + 3]};
      uint32_t elapsed_us = micros() - this->probe_start_us_;
      rtt_ms = static_cast<float>(elapsed_us) / 1000.0f;
      return true;
    }
    pos += rdlen;
  }
  return false;
}

// ============================================================================
// HTTP Lightweight Reachability Check over TCP Socket
// ============================================================================

bool W5500WanMonitor::start_http_connect_() {
  if (is_zero_ip_(this->http_resolved_ip_)) return false;
  if (!this->sock_open_(SOCK_HTTP, SN_MR_TCP, this->next_ephemeral_port_())) {
    return false;
  }

  uint8_t bsb = sock_reg_bsb_(SOCK_HTTP);
  this->w5500_write_(SN_DIPR, bsb, this->http_resolved_ip_.data(), 4);
  this->w5500_write_u16_(SN_DPORT, bsb, this->http_check_port_);
  this->probe_start_us_ = micros();
  this->sock_cmd_(SOCK_HTTP, SN_CR_CONNECT);
  return true;
}

bool W5500WanMonitor::send_http_request_() {
  std::string req = "HEAD " + this->http_check_path_ + " HTTP/1.1\r\n" +
                    "Host: " + this->http_check_host_ + "\r\n" +
                    "User-Agent: ESPHome-W5500\r\n" +
                    "Connection: close\r\n\r\n";
  return this->sock_send_data_(SOCK_HTTP,
                               reinterpret_cast<const uint8_t *>(req.data()),
                               req.size());
}

// ============================================================================
// Main Non-Blocking Finite State Machine
// ============================================================================

void W5500WanMonitor::loop() {
  uint32_t now = millis();

  // Retry W5500 init every 10s if hardware wasn't detected at boot
  if (!this->chip_ready_) {
    if (now - this->state_start_ms_ >= 10000) {
      this->state_start_ms_ = now;
      this->chip_ready_ = this->init_w5500_chip_();
      if (this->chip_ready_) {
        this->update_phy_status_(true);
        this->state_ = State::WAIT_LINK;
      }
    }
    return;
  }

  // Poll Ethernet PHY link every 1 second
  if (now - this->last_phy_poll_ms_ >= 1000) {
    this->last_phy_poll_ms_ = now;
    bool was_up = this->link_up_;
    this->update_phy_status_(false);

    if (!this->link_up_ && was_up) {
      // Ethernet cable unplugged or Cable Router rebooted
      this->sock_close_(SOCK_DHCP);
      this->sock_close_(SOCK_PING);
      this->sock_close_(SOCK_DNS);
      this->sock_close_(SOCK_HTTP);
      if (!this->use_static_ip_) {
        this->has_ip_ = false;
      }
      this->gw_ok_ = false;
      this->primary_ok_ = false;
      this->secondary_ok_ = false;
      this->dns_ok_ = false;
      this->http_ok_ = false;
      this->update_sla_and_publish_();
      this->state_ = State::WAIT_LINK;
      this->state_start_ms_ = now;
      return;
    }
  }

  switch (this->state_) {
    case State::INIT_CHIP:
      this->state_ = State::WAIT_LINK;
      break;

    case State::WAIT_LINK:
      if (this->link_up_) {
        if (this->use_static_ip_ || this->has_ip_) {
          this->state_ = State::IDLE;
          this->last_cycle_ms_ = now - this->update_interval_ms_;  // Run first cycle immediately
        } else {
          if (this->status_summary_sensor_ != nullptr) {
            this->status_summary_sensor_->publish_state("Acquiring DHCP");
          }
          this->state_ = State::DHCP_DISCOVER;
        }
        this->state_start_ms_ = now;
      }
      break;

    case State::DHCP_DISCOVER:
      this->dhcp_xid_++;
      if (this->send_dhcp_packet_(DHCP_MSG_DISCOVER)) {
        ESP_LOGD(TAG, "Sent DHCPDISCOVER (xid=0x%08" PRIX32 ")", this->dhcp_xid_);
        this->state_ = State::DHCP_WAIT_OFFER;
        this->state_start_ms_ = now;
      } else if (now - this->state_start_ms_ >= 5000) {
        this->state_start_ms_ = now;
      }
      break;

    case State::DHCP_WAIT_OFFER:
      if (this->poll_dhcp_reply_(DHCP_MSG_OFFER)) {
        ESP_LOGI(TAG, "DHCP Offer: %s (GW %s, DNS %s)",
                 ip_to_str_(this->dhcp_offered_ip_).c_str(),
                 ip_to_str_(this->dhcp_offered_gw_).c_str(),
                 ip_to_str_(this->dhcp_offered_dns_).c_str());
        this->state_ = State::DHCP_REQUEST;
        this->state_start_ms_ = now;
      } else if (now - this->state_start_ms_ >= 4000) {
        ESP_LOGW(TAG, "DHCP Offer timeout, retrying...");
        this->sock_close_(SOCK_DHCP);
        this->state_ = State::DHCP_DISCOVER;
        this->state_start_ms_ = now;
      }
      break;

    case State::DHCP_REQUEST:
      if (this->send_dhcp_packet_(DHCP_MSG_REQUEST)) {
        this->state_ = State::DHCP_WAIT_ACK;
        this->state_start_ms_ = now;
      } else {
        this->state_ = State::DHCP_DISCOVER;
        this->state_start_ms_ = now;
      }
      break;

    case State::DHCP_WAIT_ACK:
      if (this->poll_dhcp_reply_(DHCP_MSG_ACK)) {
        this->sock_close_(SOCK_DHCP);
        this->cur_dns_ = is_zero_ip_(this->dhcp_offered_dns_)
                             ? std::array<uint8_t, 4>{1, 1, 1, 1}
                             : this->dhcp_offered_dns_;
        this->apply_network_config_(this->dhcp_offered_ip_,
                                    this->dhcp_offered_gw_,
                                    this->dhcp_offered_subnet_);
        this->has_ip_ = true;

        uint32_t renew_sec = std::max<uint32_t>(300, std::min<uint32_t>(86400, this->dhcp_lease_sec_ / 2));
        this->dhcp_renew_at_ms_ = now + (renew_sec * 1000UL);
        ESP_LOGI(TAG, "DHCP ACK! IP=%s GW=%s DNS=%s (renew in %" PRIu32 "s)",
                 ip_to_str_(this->cur_ip_).c_str(),
                 ip_to_str_(this->cur_gw_).c_str(),
                 ip_to_str_(this->cur_dns_).c_str(), renew_sec);

        this->state_ = State::IDLE;
        this->last_cycle_ms_ = now - this->update_interval_ms_;  // Probe immediately
      } else if (now - this->state_start_ms_ >= 4000) {
        ESP_LOGW(TAG, "DHCP ACK timeout, restarting DHCP...");
        this->sock_close_(SOCK_DHCP);
        this->state_ = State::DHCP_DISCOVER;
        this->state_start_ms_ = now;
      }
      break;

    case State::IDLE:
      if (!this->link_up_) {
        this->state_ = State::WAIT_LINK;
        break;
      }
      if (!this->use_static_ip_ && static_cast<int32_t>(now - this->dhcp_renew_at_ms_) >= 0) {
        ESP_LOGI(TAG, "Renewing DHCP lease...");
        this->state_ = State::DHCP_DISCOVER;
        this->state_start_ms_ = now;
        break;
      }
      if (now - this->last_cycle_ms_ >= this->update_interval_ms_) {
        this->last_cycle_ms_ = now;
        this->gw_ok_ = false;
        this->gw_rtt_ms_ = NAN;
        this->primary_ok_ = false;
        this->primary_rtt_ms_ = NAN;
        this->secondary_ok_ = false;
        this->secondary_rtt_ms_ = NAN;
        this->dns_ok_ = false;
        this->dns_rtt_ms_ = NAN;
        this->http_ok_ = false;
        this->http_rtt_ms_ = NAN;
        this->state_ = State::PING_GATEWAY_SEND;
      }
      break;

    case State::PING_GATEWAY_SEND:
      if (!is_zero_ip_(this->cur_gw_) && this->send_icmp_echo_(this->cur_gw_)) {
        this->state_ = State::PING_GATEWAY_WAIT;
        this->state_start_ms_ = now;
      } else {
        this->gw_window_.push(false);
        this->state_ = State::PING_PRIMARY_SEND;
      }
      break;

    case State::PING_GATEWAY_WAIT:
      if (this->poll_icmp_reply_(this->cur_gw_, this->gw_rtt_ms_)) {
        this->gw_ok_ = true;
        this->gw_window_.push(true);
        this->sock_close_(SOCK_PING);
        this->state_ = State::PING_PRIMARY_SEND;
      } else if (now - this->state_start_ms_ >= this->ping_timeout_ms_) {
        this->gw_window_.push(false);
        this->sock_close_(SOCK_PING);
        this->state_ = State::PING_PRIMARY_SEND;
      }
      break;

    case State::PING_PRIMARY_SEND:
      if (this->send_icmp_echo_(this->primary_target_)) {
        this->state_ = State::PING_PRIMARY_WAIT;
        this->state_start_ms_ = now;
      } else {
        this->primary_window_.push(false);
        this->state_ = State::PING_SECONDARY_SEND;
      }
      break;

    case State::PING_PRIMARY_WAIT:
      if (this->poll_icmp_reply_(this->primary_target_, this->primary_rtt_ms_)) {
        this->primary_ok_ = true;
        this->primary_window_.push(true);
        if (this->has_prev_primary_rtt_) {
          this->primary_jitter_ms_ = std::fabs(this->primary_rtt_ms_ - this->prev_primary_rtt_ms_);
        }
        this->prev_primary_rtt_ms_ = this->primary_rtt_ms_;
        this->has_prev_primary_rtt_ = true;
        this->sock_close_(SOCK_PING);
        this->state_ = State::PING_SECONDARY_SEND;
      } else if (now - this->state_start_ms_ >= this->ping_timeout_ms_) {
        this->primary_window_.push(false);
        this->sock_close_(SOCK_PING);
        this->state_ = State::PING_SECONDARY_SEND;
      }
      break;

    case State::PING_SECONDARY_SEND:
      if (this->send_icmp_echo_(this->secondary_target_)) {
        this->state_ = State::PING_SECONDARY_WAIT;
        this->state_start_ms_ = now;
      } else {
        this->secondary_window_.push(false);
        this->state_ = State::DNS_SEND;
      }
      break;

    case State::PING_SECONDARY_WAIT:
      if (this->poll_icmp_reply_(this->secondary_target_, this->secondary_rtt_ms_)) {
        this->secondary_ok_ = true;
        this->secondary_window_.push(true);
        this->sock_close_(SOCK_PING);
        this->state_ = State::DNS_SEND;
      } else if (now - this->state_start_ms_ >= this->ping_timeout_ms_) {
        this->secondary_window_.push(false);
        this->sock_close_(SOCK_PING);
        this->state_ = State::DNS_SEND;
      }
      break;

    case State::DNS_SEND:
      if (this->send_dns_query_(this->dns_query_host_)) {
        this->state_ = State::DNS_WAIT;
        this->state_start_ms_ = now;
      } else {
        this->state_ = State::HTTP_RESOLVE_SEND;
      }
      break;

    case State::DNS_WAIT: {
      std::array<uint8_t, 4> dummy_ip = {0, 0, 0, 0};
      if (this->poll_dns_reply_(dummy_ip, this->dns_rtt_ms_)) {
        this->dns_ok_ = true;
        this->sock_close_(SOCK_DNS);
        this->state_ = State::HTTP_RESOLVE_SEND;
      } else if (now - this->state_start_ms_ >= this->ping_timeout_ms_) {
        this->sock_close_(SOCK_DNS);
        this->state_ = State::HTTP_RESOLVE_SEND;
      }
      break;
    }

    case State::HTTP_RESOLVE_SEND:
      // Reuse cached HTTP host IP for 10 minutes to minimize DNS traffic
      if (!is_zero_ip_(this->http_resolved_ip_) &&
          (now - this->http_dns_cached_at_ms_ < 600000UL)) {
        this->state_ = State::HTTP_CONNECT;
      } else if (this->send_dns_query_(this->http_check_host_)) {
        this->state_ = State::HTTP_RESOLVE_WAIT;
        this->state_start_ms_ = now;
      } else {
        this->state_ = State::PUBLISH_CYCLE;
      }
      break;

    case State::HTTP_RESOLVE_WAIT: {
      float dummy_rtt = 0.0f;
      if (this->poll_dns_reply_(this->http_resolved_ip_, dummy_rtt)) {
        this->http_dns_cached_at_ms_ = now;
        this->sock_close_(SOCK_DNS);
        this->state_ = State::HTTP_CONNECT;
      } else if (now - this->state_start_ms_ >= this->ping_timeout_ms_) {
        this->sock_close_(SOCK_DNS);
        this->state_ = State::PUBLISH_CYCLE;
      }
      break;
    }

    case State::HTTP_CONNECT:
      if (this->start_http_connect_()) {
        this->state_ = State::HTTP_WAIT_CONNECT;
        this->state_start_ms_ = now;
      } else {
        this->state_ = State::PUBLISH_CYCLE;
      }
      break;

    case State::HTTP_WAIT_CONNECT: {
      uint8_t bsb = sock_reg_bsb_(SOCK_HTTP);
      uint8_t sr = this->w5500_read_u8_(SN_SR, bsb);
      uint8_t ir = this->w5500_read_u8_(SN_IR, bsb);
      if (sr == SN_SR_ESTABLISHED) {
        if (this->send_http_request_()) {
          this->state_ = State::HTTP_WAIT_RESPONSE;
          this->state_start_ms_ = now;
        } else {
          this->sock_close_(SOCK_HTTP);
          this->state_ = State::PUBLISH_CYCLE;
        }
      } else if (sr == SN_SR_CLOSED || (ir & SN_IR_TIMEOUT) ||
                 (now - this->state_start_ms_ >= 3000)) {
        this->sock_close_(SOCK_HTTP);
        this->state_ = State::PUBLISH_CYCLE;
      }
      break;
    }

    case State::HTTP_WAIT_RESPONSE: {
      uint16_t avail = this->sock_rx_available_(SOCK_HTTP);
      if (avail >= 12) {
        uint8_t resp[32] = {0};
        size_t to_read = std::min<size_t>(avail, sizeof(resp) - 1);
        this->sock_read_rx_(SOCK_HTTP, resp, to_read);
        if (std::strncmp(reinterpret_cast<const char *>(resp), "HTTP/1.", 7) == 0) {
          char code_first = static_cast<char>(resp[9]);
          if (code_first == '2' || code_first == '3') {
            this->http_ok_ = true;
            this->http_rtt_ms_ = static_cast<float>(micros() - this->probe_start_us_) / 1000.0f;
          }
        }
        this->sock_cmd_(SOCK_HTTP, SN_CR_DISCON);
        this->sock_close_(SOCK_HTTP);
        this->state_ = State::PUBLISH_CYCLE;
      } else {
        uint8_t sr = this->w5500_read_u8_(SN_SR, sock_reg_bsb_(SOCK_HTTP));
        if (sr == SN_SR_CLOSED || sr == SN_SR_CLOSE_WAIT ||
            (now - this->state_start_ms_ >= 3000)) {
          this->sock_close_(SOCK_HTTP);
          this->state_ = State::PUBLISH_CYCLE;
        }
      }
      break;
    }

    case State::PUBLISH_CYCLE:
      this->update_sla_and_publish_();
      this->state_ = State::IDLE;
      break;
  }
}

// ============================================================================
// SLA Tracking & Publishing
// ============================================================================

void W5500WanMonitor::update_sla_and_publish_() {
  uint32_t now = millis();
  bool online_now = this->link_up_ && this->has_ip_ && (this->primary_ok_ || this->secondary_ok_);

  if (this->monitor_start_ms_ == 0) {
    this->monitor_start_ms_ = now;
  }

  if (online_now) {
    if (!this->ever_online_) {
      this->ever_online_ = true;
    }
    if (this->in_outage_) {
      uint32_t dur_s = (now - this->outage_start_ms_) / 1000UL;
      this->last_outage_duration_s_ = dur_s;
      this->completed_downtime_s_ += dur_s;
      this->in_outage_ = false;
      ESP_LOGI(TAG, "WAN RECOVERED after %" PRIu32 " seconds", dur_s);
    }
  } else if (this->ever_online_ && !this->in_outage_) {
    this->in_outage_ = true;
    this->outage_start_ms_ = now;
    this->outage_count_++;
    ESP_LOGW(TAG, "WAN OUTAGE #%" PRIu32 " detected!", this->outage_count_);
  }

  this->wan_online_ = online_now;

  uint32_t active_downtime_s = this->in_outage_ ? ((now - this->outage_start_ms_) / 1000UL) : 0;
  uint32_t total_down_s = this->completed_downtime_s_ + active_downtime_s;
  uint32_t elapsed_s = std::max<uint32_t>(1, (now - this->monitor_start_ms_) / 1000UL);
  float uptime_pct = 100.0f * (1.0f - (static_cast<float>(total_down_s) / static_cast<float>(elapsed_s)));
  if (uptime_pct < 0.0f) uptime_pct = 0.0f;
  if (uptime_pct > 100.0f) uptime_pct = 100.0f;

  float gw_loss = this->gw_window_.loss_percent();
  float p_loss = this->primary_window_.loss_percent();
  float s_loss = this->secondary_window_.loss_percent();

  this->degraded_ = online_now &&
                    (p_loss >= 2.0f || s_loss >= 2.0f || gw_loss >= 2.0f ||
                     (!std::isnan(this->primary_rtt_ms_) && this->primary_rtt_ms_ > 80.0f) ||
                     !this->dns_ok_ || !this->http_ok_);

  // Publish binary sensors
  if (this->wan_online_sensor_ != nullptr) this->wan_online_sensor_->publish_state(online_now);
  if (this->dns_ok_sensor_ != nullptr) this->dns_ok_sensor_->publish_state(this->dns_ok_);
  if (this->http_ok_sensor_ != nullptr) this->http_ok_sensor_->publish_state(this->http_ok_);

  // Publish numeric sensors
  if (this->gateway_ping_sensor_ != nullptr) this->gateway_ping_sensor_->publish_state(this->gw_rtt_ms_);
  if (this->gateway_loss_sensor_ != nullptr) this->gateway_loss_sensor_->publish_state(gw_loss);
  if (this->primary_ping_sensor_ != nullptr) this->primary_ping_sensor_->publish_state(this->primary_rtt_ms_);
  if (this->primary_jitter_sensor_ != nullptr && !std::isnan(this->primary_jitter_ms_)) {
    this->primary_jitter_sensor_->publish_state(this->primary_jitter_ms_);
  }
  if (this->primary_loss_sensor_ != nullptr) this->primary_loss_sensor_->publish_state(p_loss);
  if (this->secondary_ping_sensor_ != nullptr) this->secondary_ping_sensor_->publish_state(this->secondary_rtt_ms_);
  if (this->secondary_loss_sensor_ != nullptr) this->secondary_loss_sensor_->publish_state(s_loss);
  if (this->dns_latency_sensor_ != nullptr) this->dns_latency_sensor_->publish_state(this->dns_rtt_ms_);
  if (this->http_latency_sensor_ != nullptr) this->http_latency_sensor_->publish_state(this->http_rtt_ms_);
  if (this->outage_count_sensor_ != nullptr) this->outage_count_sensor_->publish_state(this->outage_count_);
  if (this->last_outage_duration_sensor_ != nullptr) {
    this->last_outage_duration_sensor_->publish_state(this->last_outage_duration_s_);
  }
  if (this->total_downtime_sensor_ != nullptr) this->total_downtime_sensor_->publish_state(total_down_s);
  if (this->uptime_percent_sensor_ != nullptr) this->uptime_percent_sensor_->publish_state(uptime_pct);

  // Publish human-readable status summary
  if (this->status_summary_sensor_ != nullptr) {
    std::string summary;
    if (!this->link_up_) {
      summary = "Ethernet Link Down";
    } else if (!this->has_ip_) {
      summary = "No DHCP Lease";
    } else if (!online_now) {
      summary = this->gw_ok_ ? "ISP Outage (Router OK)" : "Cable Router Unreachable";
    } else if (p_loss >= 2.0f || s_loss >= 2.0f) {
      summary = "Degraded (Packet Loss)";
    } else if (!this->dns_ok_) {
      summary = "Degraded (DNS Issue)";
    } else if (!this->http_ok_) {
      summary = "Degraded (HTTP Issue)";
    } else if (!std::isnan(this->primary_rtt_ms_) && this->primary_rtt_ms_ > 80.0f) {
      summary = "Degraded (High Latency)";
    } else {
      summary = "Healthy";
    }
    this->status_summary_sensor_->publish_state(summary);
  }

  ESP_LOGI(TAG, "Cycle: Online=%s | GW=%.1fms(%.1f%%) | 1.1.1.1=%.1fms(%.1f%%) | 8.8.8.8=%.1fms(%.1f%%) | DNS=%.1fms | HTTP=%.1fms | Uptime=%.2f%%",
           online_now ? "YES" : "NO",
           this->gw_rtt_ms_, gw_loss,
           this->primary_rtt_ms_, p_loss,
           this->secondary_rtt_ms_, s_loss,
           this->dns_rtt_ms_, this->http_rtt_ms_, uptime_pct);
}

std::string W5500WanMonitor::ip_to_str_(const std::array<uint8_t, 4> &ip) {
  char buf[16];
  std::snprintf(buf, sizeof(buf), "%u.%u.%u.%u", ip[0], ip[1], ip[2], ip[3]);
  return std::string(buf);
}

bool W5500WanMonitor::is_zero_ip_(const std::array<uint8_t, 4> &ip) {
  return ip[0] == 0 && ip[1] == 0 && ip[2] == 0 && ip[3] == 0;
}

}  // namespace w5500_wan_monitor
}  // namespace esphome

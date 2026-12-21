#include "idotmatrix.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>

#include "ErriezCRC32.h"
#include "fonts.h"

namespace esphome {
namespace idotmatrix {

// ---------------------------------------------------------------------------
// Komponente
// ---------------------------------------------------------------------------


void IDotMatrix::setup() {
  // Panel-Adresse: YAML-Wert (mac_address beim ble_client) gewinnt, sonst der
  // zuletzt im Web-UI eingetragene Wert aus den Preferences.
  this->mac_pref_ = global_preferences->make_preference<uint64_t>(fnv1_hash("idotmatrix_panel_mac"));
  uint64_t stored = 0;
  const bool have_stored = this->mac_pref_.load(&stored) && stored != 0;
  const uint64_t configured = this->parent_ != nullptr ? this->parent_->get_address() : 0;
  if (configured != 0 && stored != configured) {
    this->mac_pref_.save(&configured);
    this->mac_pref_.sync();
  }
  const uint64_t chosen = configured != 0 ? configured : (have_stored ? stored : 0);
  if (chosen != 0) {
    this->panel_mac_ = chosen;
    if (configured == 0 && this->parent_ != nullptr)
      this->parent_->set_address(chosen);
    ESP_LOGI(TAG, "Panel-Adresse: %s", format_mac_(chosen).c_str());
  } else {
    ESP_LOGW(TAG, "noch keine Panel-Adresse gesetzt – im Web-UI unter 'Panel-Adresse' AA:BB:CC:DD:EE:FF eintragen");
  }
}

bool IDotMatrix::parse_mac_(const std::string &in, uint64_t *out) {
  uint64_t value = 0;
  int digits = 0;
  for (char ch : in) {
    if (ch >= '0' && ch <= '9') {
      value = (value << 4) | static_cast<uint64_t>(ch - '0');
      digits++;
    } else if (ch >= 'a' && ch <= 'f') {
      value = (value << 4) | static_cast<uint64_t>(ch - 'a' + 10);
      digits++;
    } else if (ch >= 'A' && ch <= 'F') {
      value = (value << 4) | static_cast<uint64_t>(ch - 'A' + 10);
      digits++;
    } else if (ch == ':' || ch == '-' || ch == ' ' || ch == '.') {
      continue;
    } else {
      return false;
    }
    if (digits > 12)
      return false;
  }
  if (digits != 12)
    return false;
  *out = value;
  return true;
}

std::string IDotMatrix::format_mac_(uint64_t mac) {
  char buf[18];
  snprintf(buf, sizeof(buf), "%02X:%02X:%02X:%02X:%02X:%02X", static_cast<unsigned>((mac >> 40) & 0xFF),
           static_cast<unsigned>((mac >> 32) & 0xFF), static_cast<unsigned>((mac >> 24) & 0xFF),
           static_cast<unsigned>((mac >> 16) & 0xFF), static_cast<unsigned>((mac >> 8) & 0xFF),
           static_cast<unsigned>(mac & 0xFF));
  return std::string(buf);
}

void IDotMatrix::set_panel_mac(const std::string &mac) {
  uint64_t value = 0;
  if (!parse_mac_(mac, &value) || value == 0) {
    ESP_LOGW(TAG, "Panel-Adresse unbrauchbar: '%s' (erwartet AA:BB:CC:DD:EE:FF)", mac.c_str());
    if (this->mac_text_ != nullptr)
      this->mac_text_->publish_state(this->panel_mac_ != 0 ? format_mac_(this->panel_mac_) : "");
    return;
  }
  if (this->mac_text_ != nullptr)
    this->mac_text_->publish_state(format_mac_(value));
  if (value == this->panel_mac_)
    return;
  this->panel_mac_ = value;
  this->mac_pref_.save(&value);
  this->mac_pref_.sync();
  if (this->parent_ != nullptr) {
    this->parent_->disconnect();
    this->parent_->set_address(value);
  }
  ESP_LOGI(TAG, "Panel-Adresse gesetzt: %s – verbinde neu", format_mac_(value).c_str());
  this->mac_synced_ = true;
}

void IDotMatrix::dump_config() {
  ESP_LOGCONFIG(TAG, "iDotMatrix BLE:");
  ESP_LOGCONFIG(TAG, "  Textzelle: %ux%u", this->text_cell_ >= 32 ? 16 : 8, this->text_cell_ >= 32 ? 32 : 16);
  ESP_LOGCONFIG(TAG, "  Textmodus: %u, Tempo: %u, Farbmodus: %u", this->mode_, this->speed_, this->color_mode_);
}

light::LightTraits IDotMatrix::get_traits() {
  auto traits = light::LightTraits();
  traits.set_supported_color_modes({light::ColorMode::RGB});
  return traits;
}

void IDotMatrix::write_state(light::LightState *state) {
  float fr = 0.0f, fg = 0.0f, fb = 0.0f, fbright = 0.0f;
  state->current_values_as_rgb(&fr, &fg, &fb);
  state->current_values_as_brightness(&fbright);

  uint8_t r = static_cast<uint8_t>(lroundf(fr * 255.0f));
  uint8_t g = static_cast<uint8_t>(lroundf(fg * 255.0f));
  uint8_t b = static_cast<uint8_t>(lroundf(fb * 255.0f));
  uint8_t br = static_cast<uint8_t>(lroundf(fbright * 100.0f));
  if (br < 5)
    br = 5;  // das Gerät nimmt 5..100 an
  if (br > 100)
    br = 100;

  if (this->r_ != r || this->g_ != g || this->b_ != b)
    this->set_color(r, g, b);
  if (this->brightness_ != br)
    this->set_brightness(static_cast<float>(br));
}

// ---------------------------------------------------------------------------
// BLE
// ---------------------------------------------------------------------------

void IDotMatrix::gattc_event_handler(esp_gattc_cb_event_t event, esp_gatt_if_t gattc_if,
                                        esp_ble_gattc_cb_param_t *param) {
  switch (event) {
    case ESP_GATTC_OPEN_EVT:
      ESP_LOGD(TAG, "OPEN status=%d conn_id=%d", param->open.status, param->open.conn_id);
      break;

    case ESP_GATTC_DISCONNECT_EVT:
      ESP_LOGI(TAG, "Verbindung getrennt (reason=%d)", param->disconnect.reason);
      this->node_state = esp32_ble_tracker::ClientState::DISCONNECTING;
      this->handle_ = 0;
      this->connected_ = false;
      this->resend_ = false;
      this->queue_.clear();
      break;

    case ESP_GATTC_SEARCH_CMPL_EVT: {
      auto *chr = this->parent()->get_characteristic(this->service_uuid_, this->notify_uuid_);
      if (chr == nullptr) {
        ESP_LOGE(TAG, "Melde-Charakteristik 0xFA03 nicht gefunden");
        break;
      }
      esp_err_t ret = esp_ble_gattc_register_for_notify(gattc_if, this->parent()->get_remote_bda(), chr->handle);
      if (ret != ESP_OK)
        ESP_LOGE(TAG, "Notify-Registrierung fehlgeschlagen: %d", ret);
      break;
    }

    case ESP_GATTC_REG_FOR_NOTIFY_EVT: {
      if (param->reg_for_notify.status != ESP_GATT_OK) {
        ESP_LOGE(TAG, "Notify-Registrierung abgelehnt: %d", param->reg_for_notify.status);
        break;
      }
      auto *chr = this->parent()->get_characteristic(this->service_uuid_, this->write_uuid_);
      if (chr == nullptr) {
        ESP_LOGE(TAG, "Schreib-Charakteristik 0xFA02 nicht gefunden");
        break;
      }
      this->handle_ = chr->handle;
      this->write_no_response_ = (chr->properties & ESP_GATT_CHAR_PROP_BIT_WRITE_NR) != 0;
      this->node_state = esp32_ble_tracker::ClientState::ESTABLISHED;
      this->connected_ = true;
      this->connected_at_ = millis();
      this->resend_ = false;
      this->last_write_ = 0;
      ESP_LOGI(TAG, "verbunden: handle=%u, ohne Antwort=%s, MTU=%u", this->handle_,
               this->write_no_response_ ? "ja" : "nein", this->mtu_);
      break;
    }

    case ESP_GATTC_CFG_MTU_EVT:
      this->mtu_ = param->cfg_mtu.mtu;
      ESP_LOGI(TAG, "MTU=%u", this->mtu_);
      break;

    case ESP_GATTC_NOTIFY_EVT: {
      char buf[4];
      std::string hex;
      for (int i = 0; i < param->notify.value_len && i < 8; i++) {
        snprintf(buf, sizeof(buf), "%02x ", param->notify.value[i]);
        hex += buf;
      }
      ESP_LOGD(TAG, "Meldung (%u): %s", param->notify.value_len, hex.c_str());
      break;
    }

    default:
      break;
  }
}

// ---------------------------------------------------------------------------
// Sende-Schleife
// ---------------------------------------------------------------------------

void IDotMatrix::loop() {
  // Erst nach dem Setup ist die Text-Entitaet sicher registriert: gespeicherte
  // Adresse einmal ans Web-UI melden.
  if (!this->mac_synced_ && this->mac_text_ != nullptr && this->panel_mac_ != 0) {
    this->mac_text_->publish_state(format_mac_(this->panel_mac_));
    this->mac_synced_ = true;
  }
  // Auswahlfelder einmal auf die Vorgaben aus der YAML stellen
  if (!this->mode_sel_synced_ && this->text_mode_select_ != nullptr) {
    this->text_mode_select_->publish_state(static_cast<size_t>(this->mode_));
    this->mode_sel_synced_ = true;
  }
  if (!this->color_sel_synced_ && this->text_color_mode_select_ != nullptr) {
    this->text_color_mode_select_->publish_state(static_cast<size_t>(this->color_mode_));
    this->color_sel_synced_ = true;
  }
  if (!this->font_sel_synced_ && this->font_select_ != nullptr) {
    this->font_select_->publish_state(static_cast<size_t>(this->font_));
    this->font_sel_synced_ = true;
  }
  if (!this->size_sel_synced_ && this->text_size_select_ != nullptr) {
    this->text_size_select_->publish_state(static_cast<size_t>(this->text_cell_ >= 32 ? 1 : 0));
    this->size_sel_synced_ = true;
  }
  if (!this->connected_ || this->handle_ == 0)
    return;

  uint32_t now = millis();

  // Nach dem Verbinden: Grundzustand setzen und den letzten Text erneut schicken
  if (!this->resend_ && now - this->connected_at_ >= 1500) {
    this->resend_ = true;
    this->queue_.clear();
    this->enqueue_raw_(command_(0x07, 0x01, {static_cast<uint8_t>(this->screen_ ? 1 : 0)}));
    this->enqueue_raw_(command_(0x04, 0x80, {this->brightness_}));
    if (!this->text_.empty())
      this->enqueue_raw_(this->build_text_packet_(this->text_));
    ESP_LOGI(TAG, "Grundzustand gesendet (Bildschirm %s, Helligkeit %u, Text %u Zeichen)", this->screen_ ? "an" : "aus",
             this->brightness_, this->text_.size());
  }

  if (this->queue_.empty())
    return;
  if (now - this->last_write_ < 20)
    return;  // wie die App: Pakete 20 ms auseinander

  auto &front = this->queue_.front();
  esp_err_t ret = esp_ble_gattc_write_char(
      this->parent()->get_gattc_if(), this->parent()->get_conn_id(), this->handle_, static_cast<uint16_t>(front.size()),
      front.data(), this->write_no_response_ ? ESP_GATT_WRITE_TYPE_NO_RSP : ESP_GATT_WRITE_TYPE_RSP,
      ESP_GATT_AUTH_REQ_NONE);
  this->last_write_ = now;
  if (ret == ESP_OK) {
    this->queue_.pop_front();
  } else {
    ESP_LOGD(TAG, "Schreiben fehlgeschlagen (%d), nächster Versuch", ret);
  }
}

// ---------------------------------------------------------------------------
// Befehle
// ---------------------------------------------------------------------------

std::vector<uint8_t> IDotMatrix::command_(uint8_t opcode, uint8_t subcommand, const std::vector<uint8_t> &payload) {
  const uint16_t len = static_cast<uint16_t>(4 + payload.size());
  std::vector<uint8_t> out;
  out.reserve(len);
  out.push_back(len & 0xFF);
  out.push_back((len >> 8) & 0xFF);
  out.push_back(opcode);
  out.push_back(subcommand);
  out.insert(out.end(), payload.begin(), payload.end());
  return out;
}

void IDotMatrix::set_color(uint8_t r, uint8_t g, uint8_t b) {
  this->r_ = r;
  this->g_ = g;
  this->b_ = b;
}

void IDotMatrix::set_screen(bool on) {
  this->screen_ = on;
  if (!this->connected_)
    return;
  this->send_command_(command_(0x07, 0x01, {static_cast<uint8_t>(on ? 1 : 0)}));
  ESP_LOGI(TAG, "Bildschirm %s", on ? "an" : "aus");
}

void IDotMatrix::set_brightness(float percent) {
  if (percent < 5.0f)
    percent = 5.0f;
  if (percent > 100.0f)
    percent = 100.0f;
  this->brightness_ = static_cast<uint8_t>(lroundf(percent));
  if (!this->connected_)
    return;
  this->send_command_(command_(0x04, 0x80, {this->brightness_}));
}

void IDotMatrix::set_text(const std::string &text) {
  this->text_ = sanitize_(text);
  ESP_LOGI(TAG, "Text anzeigen (%u Zeichen): '%s'", this->text_.size(), this->text_.c_str());
  if (!this->connected_)
    return;
  this->queue_.clear();  // alte, halb gesendete Texte verwerfen
  this->enqueue_raw_(this->build_text_packet_(this->text_));
}

void IDotMatrix::set_text_speed_value(float speed) {
  uint8_t v = static_cast<uint8_t>(lroundf(speed));
  if (v == this->speed_)
    return;
  this->speed_ = v;
  this->refresh();
}

void IDotMatrix::set_text_mode_index(uint8_t index) {
  if (index > 8 || index == this->mode_)
    return;
  this->mode_ = index;
  this->refresh();
}

void IDotMatrix::set_text_color_mode_index(uint8_t index) {
  if (index > 5 || index == this->color_mode_)
    return;
  this->color_mode_ = index;
  this->refresh();
}

void IDotMatrix::set_font_index(uint8_t index) {
  if (index >= FONT_COUNT || index == this->font_)
    return;
  this->font_ = index;
  this->refresh();
}

void IDotMatrix::set_text_size_index(uint8_t index) {
  const uint8_t cell = index == 0 ? 16 : 32;
  if (cell == this->text_cell_)
    return;
  this->text_cell_ = cell;
  this->refresh();
}

void IDotMatrix::set_text_mode_value(float mode) {
  if (mode < 0.0f)
    return;
  this->set_text_mode_index(static_cast<uint8_t>(lroundf(mode)));
}

void IDotMatrix::set_text_color_mode_value(float mode) {
  if (mode < 0.0f)
    return;
  this->set_text_color_mode_index(static_cast<uint8_t>(lroundf(mode)));
}

// ---------------------------------------------------------------------------
// Textnachricht
// ---------------------------------------------------------------------------

std::string IDotMatrix::sanitize_(const std::string &in) {
  std::string out;
  out.reserve(in.size());
  for (char c : in) {
    unsigned char u = static_cast<unsigned char>(c);
    if (u >= FONT_FIRST && u <= FONT_LAST) {
      out.push_back(c);
    } else if (u == '\n' || u == '\r' || u == '\t') {
      out.push_back(' ');
    } else if (u >= 0x80) {
      // Umlaute & Co. kommen als UTF-8-Paare an: das erste Byte schlucken,
      // damit keine Endlos-Kuddelmuddel-Zeichen entstehen.
      continue;
    } else {
      out.push_back(' ');
    }
  }
  if (out.size() > 200)
    out.resize(200);
  return out;
}

const uint8_t *IDotMatrix::glyph_(char c) const {
  unsigned char u = static_cast<unsigned char>(c);
  if (u < FONT_FIRST || u > FONT_LAST)
    u = ' ';
  const uint8_t font = this->font_ < FONT_COUNT ? this->font_ : 0;
  return FONTS[font][u - FONT_FIRST];
}

void IDotMatrix::scale_row_8_to_16_(uint8_t row, uint8_t *out) {
  uint16_t wide = 0;
  for (uint8_t i = 0; i < 8; i++) {
    if ((row >> i) & 0x01)
      wide |= static_cast<uint16_t>(0x03u << (2 * i));
  }
  out[0] = static_cast<uint8_t>(wide & 0xFF);
  out[1] = static_cast<uint8_t>((wide >> 8) & 0xFF);
}

std::vector<uint8_t> IDotMatrix::build_text_packet_(const std::string &text) const {
  const bool large = this->text_cell_ >= 32;
  const uint8_t sep = large ? 0x05 : 0x02;   // 16x32- bzw. 8x16-Zelle
  const uint8_t bytes_per_char = large ? 64 : 16;

  std::vector<uint8_t> packet;
  packet.reserve(14 + text.size() * (4 + bytes_per_char));

  // Text-Metadaten
  packet.push_back(static_cast<uint8_t>(text.size() & 0xFF));
  packet.push_back(static_cast<uint8_t>((text.size() >> 8) & 0xFF));
  packet.push_back(0x00);
  packet.push_back(0x01);
  packet.push_back(this->mode_);
  packet.push_back(this->speed_);
  packet.push_back(this->color_mode_);
  packet.push_back(this->r_);
  packet.push_back(this->g_);
  packet.push_back(this->b_);
  packet.push_back(0x00);  // Hintergrund aus (schwarz)
  packet.push_back(0x00);
  packet.push_back(0x00);
  packet.push_back(0x00);

  // Zeichen-Bitmaps
  for (char ch : text) {
    packet.push_back(sep);
    packet.push_back(0xFF);
    packet.push_back(0xFF);
    packet.push_back(0xFF);
    const uint8_t *glyph = this->glyph_(ch);
    if (!large) {
      for (uint8_t y = 0; y < 16; y++)
        packet.push_back(glyph[y]);
    } else {
      uint8_t wide[2];
      for (uint8_t y = 0; y < 32; y++) {
        scale_row_8_to_16_(glyph[y / 2], wide);
        packet.push_back(wide[0]);
        packet.push_back(wide[1]);
      }
    }
  }

  // Kopf (16 Byte)
  std::vector<uint8_t> out(16 + packet.size());
  const uint16_t total = static_cast<uint16_t>(16 + packet.size());
  out[0] = static_cast<uint8_t>(total & 0xFF);
  out[1] = static_cast<uint8_t>((total >> 8) & 0xFF);
  out[2] = 0x03;
  out[3] = 0x00;
  out[4] = 0x00;
  const uint32_t plen = static_cast<uint32_t>(packet.size());
  for (uint8_t i = 0; i < 4; i++)
    out[5 + i] = static_cast<uint8_t>((plen >> (8 * i)) & 0xFF);
  uint32_t crc = crc32Update(packet.data(), packet.size(), CRC32_INITIAL);
  crc = crc32Final(crc);
  for (uint8_t i = 0; i < 4; i++)
    out[9 + i] = static_cast<uint8_t>((crc >> (8 * i)) & 0xFF);
  out[13] = 0x00;
  out[14] = 0x00;
  out[15] = 0x0C;
  std::copy(packet.begin(), packet.end(), out.begin() + 16);
  return out;
}

// ---------------------------------------------------------------------------
// Warteschlange
// ---------------------------------------------------------------------------

void IDotMatrix::enqueue_raw_(const std::vector<uint8_t> &data) {
  const size_t chunk = (this->mtu_ > 6) ? static_cast<size_t>(this->mtu_ - 3) : 20;
  for (size_t pos = 0; pos < data.size(); pos += chunk) {
    const size_t end = std::min(data.size(), pos + chunk);
    this->queue_.emplace_back(data.begin() + pos, data.begin() + end);
  }
}

void IDotMatrix::send_command_(const std::vector<uint8_t> &data) {
  if (!this->connected_) {
    ESP_LOGD(TAG, "nicht verbunden, Befehl verworfen");
    return;
  }
  this->enqueue_raw_(data);
}

}  // namespace idotmatrix
}  // namespace esphome

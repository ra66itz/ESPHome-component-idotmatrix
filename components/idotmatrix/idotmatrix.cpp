#include "idotmatrix.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>

#include "ErriezCRC32.h"
#include "fonts.h"
#include "malmodus_page.h"
#include "pixelmaler_page.h"
#include "pixelmaler2_page.h"
#include "pixel3x5.h"
#include "scratch_ext.h"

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

  // Anzeigemodus (klassisch / Pixel-Text): YAML-Vorgabe gewinnt, sonst der
  // zuletzt im Web-UI gewaehlte Wert aus den Preferences.
  this->render_pref_ = global_preferences->make_preference<uint8_t>(fnv1_hash("idotmatrix_render_mode"));
  uint8_t rm = 0;
  if (this->render_mode_cfg_ >= 0) {
    rm = static_cast<uint8_t>(this->render_mode_cfg_);
    this->render_pref_.save(&rm);
    this->render_pref_.sync();
  } else if (!this->render_pref_.load(&rm)) {
    rm = 0;
  }
  this->render_mode_ = rm <= 1 ? rm : 0;
  ESP_LOGI(TAG, "Anzeigemodus: %s", this->render_mode_ == 1 ? "Pixel-Text (3x5, 32x32)" : "Klassisch (Panel-Text)");

  // Malmodus: eigene Seite unter http://<geraet>/mal. Der Handler haengt am
  // web_server_base (gleicher Port wie das Web-UI), unabhaengig von dessen Oberflaeche.
  // init() (startet den HTTP-Server) ruft der web_server in seinem setup() auf, und
  // zwar mit Prioritaet WIFI-1 also erst nach dem Netzwerk. Ein init() hier wuerde
  // vor lwip laufen und mit einer Assertion in tcpip_send_msg_wait_sem abstuerzen
  // (Boot-Schleife). add_handler() geht auch vor oder nach init().
  if (this->web_base_ != nullptr) {
    this->web_base_->add_handler(this);
    ESP_LOGI(TAG, "Malmodus-Seite: /mal");
    ESP_LOGI(TAG, "Pixelmaler-Hardwaretest: /pixelmaler");
  ESP_LOGI(TAG, "Pixel-Maler 2: /pixelmaler2");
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
  ESP_LOGCONFIG(TAG, "  Anzeigemodus: %s", this->render_mode_ == 1 ? "Pixel-Text (3x5, 32x32)" : "Klassisch (Panel-Text)");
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
  if (!this->render_sel_synced_ && this->render_mode_select_ != nullptr) {
    this->render_mode_select_->publish_state(static_cast<size_t>(this->render_mode_));
    this->render_sel_synced_ = true;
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
    if (this->mal_active_ && this->mal_valid_) {
      this->pixel_wanted_valid_ = false;
      this->pixel_enter_();
      this->mal_wanted_ = true;
      this->anim_last_ms_ = now;
    } else if (this->render_mode_ == 1) {
      this->pixel_enter_();
      if (!this->text_.empty())
        this->pixel_queue_update_(this->text_);
    } else if (!this->text_.empty()) {
      this->enqueue_raw_(this->build_text_packet_(this->text_));
    }
    ESP_LOGI(TAG, "Grundzustand gesendet (Bildschirm %s, Helligkeit %u, Modus %s, Text %u Zeichen)",
             this->screen_ ? "an" : "aus", this->brightness_,
             this->render_mode_ == 1 ? "Pixel-Text" : "klassisch", this->text_.size());
  }

  // Pixel-Text-Animation: naechsten Takt zeichnen, sobald die Warteschlange leer ist
  this->pump_pixel_fx_();

  // Pixelmodus: Bild zeichnen, sobald die Warteschlange abgearbeitet ist
  if (this->render_mode_ == 1 && this->pixel_wanted_valid_ && this->resend_ && this->queue_.empty()) {
    this->pixel_wanted_valid_ = false;
    this->pixel_render_(this->pixel_wanted_);
    this->pixel_commit_();
  }

  // Animation: naechstes Bild, sobald das vorige vollstaendig raus ist
  this->pump_animation_();

  // Malmodus: gemaltes Bild zeichnen, sobald die Warteschlange abgearbeitet ist
  if (this->mal_active_ && this->mal_wanted_ && !this->mal_color_receiving_ && this->resend_ && this->queue_.empty()) {
    this->mal_wanted_ = false;
    this->pixel_render_bitmap_();
    if (!this->frame_valid_)
      this->pixel_clear_enqueue_();
    const uint32_t changed = this->mal_color_valid_ ? this->pixel_diff_enqueue_rgb_() : this->pixel_diff_enqueue_();
    ESP_LOGI(TAG, "Malbild: %u Pixel geändert, %u Schreibvorgänge in der Warteschlange", changed,
             static_cast<unsigned>(this->queue_.size()));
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
  const bool changed = r != this->r_ || g != this->g_ || b != this->b_;
  this->r_ = r;
  this->g_ = g;
  this->b_ = b;
  if (changed && this->connected_) {
    if (this->mal_active_)
      this->mal_wanted_ = true;  // Malbild in der neuen Farbe neu zeichnen
    else if (this->render_mode_ == 1)
      this->pixel_queue_update_(this->text_);
  }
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
  // Ein neuer Text beendet den Malmodus (der Text soll sichtbar sein).
  this->mal_active_ = false;
  this->mal_wanted_ = false;
  this->anim_playing_ = false;
  if (!this->connected_)
    return;
  if (this->render_mode_ == 1) {
    this->pixel_queue_update_(this->text_);  // zeichnen, sobald die Warteschlange leer ist
    return;
  }
  this->queue_.clear();  // alte, halb gesendete Texte verwerfen
  if (this->canvas_) {
    // Panel steckt noch im Zeichenmodus (z. B. aus dem Malmodus): erst raus,
    // pixel_leave_ schickt dabei gleich den neuen Text hinterher.
    this->pixel_leave_();
    return;
  }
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
  if (index > 8)
    return;
  this->pixel_extra_ = 0;  // normaler Textmodus beendet einen Zusatz-Effekt
  if (index == this->mode_)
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

void IDotMatrix::set_render_mode_index(uint8_t index) {
  if (index > 1 || index == this->render_mode_)
    return;
  this->render_mode_ = index;
  this->render_pref_.save(&this->render_mode_);
  this->render_pref_.sync();
  ESP_LOGI(TAG, "Anzeigemodus: %s", index == 1 ? "Pixel-Text (3x5, 32x32)" : "Klassisch (Panel-Text)");
  if (!this->connected_)
    return;
  this->queue_.clear();
  this->pixel_wanted_valid_ = false;
  this->mal_active_ = false;
  this->mal_wanted_ = false;
  this->anim_playing_ = false;
  if (index == 1) {
    this->pixel_enter_();
    if (!this->text_.empty())
      this->pixel_queue_update_(this->text_);
  } else {
    this->pixel_leave_();
  }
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
// Pixel-Text-Modus: 32x32-Bild auf dem ESP32, differentielle Pixelbefehle
// ---------------------------------------------------------------------------
//
// Protokoll (markusressel/idotmatrix-api-client, docs/DEVICE-PROTOCOL.md,
// am Geraet verifiziert): Zeichenmodus betreten/verlassen mit 05 00 04 01 01
// bzw. ...00; einzelne Pixel setzt der Befehl
//   05 01 00 <r> <g> <b> <x> <y> <x> <y> ...   (hoechstens 255 Koordinaten)
// Der ESP32 haelt das zuletzt gesendete Bild (frame_) und schickt pro
// Textaenderung nur die Pixel, deren Farbe sich tatsaechlich aendert –
// Hintergrund und Text in je einem Befehl je Farbe.

const uint8_t *IDotMatrix::pixel_glyph_(char c) const {
  unsigned char u = static_cast<unsigned char>(c);
  if (u >= 'a' && u <= 'z')
    u = static_cast<unsigned char>(u - 'a' + 'A');
  if (u < PIXEL3X5_FIRST || u > PIXEL3X5_LAST)
    u = '?';
  return PIXEL3X5[u - PIXEL3X5_FIRST];
}

void IDotMatrix::pixel_queue_update_(const std::string &text) {
  this->pixel_wanted_ = text;
  this->pixel_wanted_valid_ = true;
}

void IDotMatrix::pixel_render_(const std::string &text) {
  // Zeilenumbruch: 6 Zeichen a 5x6 Pixel. Alle Zeilen merken (bis 40, fuer
  // senkrechtes Scrollen); der feste Text zeigt spaeter nur die ersten 5.
  const uint8_t cols = 6;
  this->pixel_lines_.clear();
  this->pixel_flat_.clear();
  std::string cur;
  size_t i = 0;
  while (i < text.size()) {
    size_t j = i;
    while (j < text.size() && text[j] != ' ')
      j++;
    std::string word = text.substr(i, j - i);
    i = j + 1;
    if (word.empty())
      continue;
    if (!this->pixel_flat_.empty())
      this->pixel_flat_ += ' ';
    this->pixel_flat_ += word;
    while (word.size() > cols) {  // zu lange Woerter hart trennen
      if (!cur.empty()) {
        this->pixel_lines_.push_back(cur);
        cur.clear();
      }
      this->pixel_lines_.push_back(word.substr(0, cols));
      word = word.substr(cols);
    }
    if (cur.empty()) {
      cur = word;
    } else if (cur.size() + 1 + word.size() <= cols) {
      cur += ' ';
      cur += word;
    } else {
      this->pixel_lines_.push_back(cur);
      cur = word;
    }
  }
  if (!cur.empty())
    this->pixel_lines_.push_back(cur);
  if (this->pixel_lines_.size() > 40)
    this->pixel_lines_.resize(40);
  this->pixel_fx_pos_ = 0;
  this->pixel_fx_blink_ = true;
  this->pixel_fx_last_ms_ = millis();
  this->pixel_render_fx_();
}

void IDotMatrix::pixel_draw_char_(char c, int16_t x0, int16_t y0, uint8_t r, uint8_t g, uint8_t b) {
  const uint8_t *glyph = this->pixel_glyph_(c);
  for (uint8_t gy = 0; gy < 5; gy++) {
    for (uint8_t gx = 0; gx < 3; gx++) {
      if (!((glyph[gy] >> gx) & 1))
        continue;
      const int16_t px = static_cast<int16_t>(x0 + gx);
      const int16_t py = static_cast<int16_t>(y0 + gy);
      if (px < 0 || px >= 32 || py < 0 || py >= 32)
        continue;
      const size_t o = (static_cast<size_t>(py) * 32 + px) * 3;
      this->target_[o] = r;
      this->target_[o + 1] = g;
      this->target_[o + 2] = b;
    }
  }
}

void IDotMatrix::pixel_draw_line_(const std::string &line, int16_t x0, int16_t y0, uint8_t r, uint8_t g, uint8_t b) {
  for (size_t k = 0; k < line.size(); k++)
    this->pixel_draw_char_(line[k], static_cast<int16_t>(x0 + static_cast<int16_t>(k * 5)), y0, r, g, b);
}

// target_ aus pixel_lines_ nach Textmodus bauen (mode_: 0 fest, 1 Laufschrift
// rechts->links, 2 links->rechts, 3 senkrecht hoch, 4 senkrecht runter,
// 5 blinken, 6 pulsieren; 7/8 wie fest).
void IDotMatrix::pixel_render_fx_() {
  memset(this->target_, 0, sizeof(this->target_));
  uint8_t fx = this->mode_;
  if (fx > 6)
    fx = 0;  // Tetris/Fuellen gibt es im Pixelmodus nicht -> feststehend
  if (this->pixel_lines_.empty())
    return;
  if (this->pixel_extra_ != 0) {
    this->pixel_render_extra_();
    return;
  }
  uint8_t r = this->r_, g = this->g_, b = this->b_;

  if (fx == 1 || fx == 2) {
    const int16_t w = static_cast<int16_t>(this->pixel_flat_.size() * 5);
    const int16_t cycle = static_cast<int16_t>(w + 32);
    const int16_t pos = static_cast<int16_t>(this->pixel_fx_pos_ % cycle);
    const int16_t x0 = fx == 1 ? static_cast<int16_t>(32 - pos) : static_cast<int16_t>(pos - w);
    this->pixel_draw_line_(this->pixel_flat_, x0, 13, r, g, b);
    return;
  }
  if (fx == 3 || fx == 4) {
    const uint8_t n = static_cast<uint8_t>(this->pixel_lines_.size());
    const int16_t h = static_cast<int16_t>(n * 6);
    const int16_t cycle = static_cast<int16_t>(h + 32);
    const int16_t pos = static_cast<int16_t>(this->pixel_fx_pos_ % cycle);
    const int16_t y0 = fx == 3 ? static_cast<int16_t>(32 - pos) : static_cast<int16_t>(pos - h);
    for (uint8_t li = 0; li < n; li++) {
      const std::string &line = this->pixel_lines_[li];
      const int16_t len = static_cast<int16_t>(line.size());
      const int16_t x0 = static_cast<int16_t>((32 - len * 5 + 1) / 2);
      this->pixel_draw_line_(line, x0, static_cast<int16_t>(y0 + li * 6), r, g, b);
    }
    return;
  }
  // fest / blinken / pulsieren: bis 5 Zeilen, zentriert
  if (fx == 5 && !this->pixel_fx_blink_)
    return;
  if (fx == 6) {
    const uint8_t span = 24;
    const uint8_t p = static_cast<uint8_t>(this->pixel_fx_pos_ % (2 * span));
    const uint8_t up = p <= span ? p : static_cast<uint8_t>(2 * span - p);
    const uint8_t f = static_cast<uint8_t>(30 + 70 * up / span);  // 30..100 %
    r = static_cast<uint8_t>(static_cast<uint16_t>(r) * f / 100);
    g = static_cast<uint8_t>(static_cast<uint16_t>(g) * f / 100);
    b = static_cast<uint8_t>(static_cast<uint16_t>(b) * f / 100);
  }
  const uint8_t n = this->pixel_lines_.size() > 5 ? 5 : static_cast<uint8_t>(this->pixel_lines_.size());
  const int16_t y0 = static_cast<int16_t>((32 - n * 6) / 2);
  for (uint8_t li = 0; li < n; li++) {
    const std::string &line = this->pixel_lines_[li];
    const int16_t len = static_cast<int16_t>(std::min<size_t>(line.size(), 6));
    const int16_t x0 = static_cast<int16_t>((32 - len * 5 + 1) / 2);
    this->pixel_draw_line_(line, x0, static_cast<int16_t>(y0 + li * 6), r, g, b);
  }
}

// Zusatz-Effekte fuer Pixel-Text, nur optisch (Ideen nach der MIT-lizenzierten
// ASCII-Sammlung ascii-magic-art: "bouncing letters", "decode reveal"):
// 1 Federn: Buchstaben fallen nacheinander von oben ein, federn kurz und
//   liegen dann; am Zyklusende rutscht alles nach unten weg.
// 2 Entschluesseln: links beginnend wird der Text sichtbar, davor flimmern
//   Zufallszeichen.
// 3 Welle: Buchstaben wogen senkrecht auf und ab.
void IDotMatrix::pixel_render_extra_() {
  const uint8_t r = this->r_, g = this->g_, b = this->b_;
  const uint8_t n = this->pixel_lines_.size() > 5 ? 5 : static_cast<uint8_t>(this->pixel_lines_.size());
  const int16_t y0 = static_cast<int16_t>((32 - n * 6) / 2);
  const uint16_t tick = static_cast<uint16_t>(this->pixel_fx_pos_);

  if (this->pixel_extra_ == 1) {
    // Fall- und Federkurve je Buchstabe (8 Pixel runter, 3 hoch, 1 hoch, ruhen)
    static const int8_t fall[] = {-8, -7, -6, -5, -4, -3, -2, -1, 0, -1, -2, -1, 0, -1, 0, 0};
    const int16_t away = tick > 170 ? static_cast<int16_t>(tick - 170) : 0;
    int16_t gi = 0;
    for (uint8_t li = 0; li < n; li++) {
      const std::string &line = this->pixel_lines_[li];
      const uint8_t len = static_cast<uint8_t>(std::min<size_t>(line.size(), 6));
      const int16_t x0 = static_cast<int16_t>((32 - len * 5 + 1) / 2);
      for (uint8_t k = 0; k < len; k++, gi++) {
        const int16_t t = static_cast<int16_t>(tick) - gi * 2;
        if (t < 0)
          continue;
        const int16_t off = t < static_cast<int16_t>(sizeof(fall)) ? fall[t] : 0;
        this->pixel_draw_char_(line[k], static_cast<int16_t>(x0 + k * 5),
                               static_cast<int16_t>(y0 + li * 6 + off + away), r, g, b);
      }
    }
    return;
  }

  if (this->pixel_extra_ == 2) {
    static const char pool[] = "ABCDEFGHJKLMNPQRSTUVWXYZ0123456789#$%&@+=";
    const uint8_t pool_len = static_cast<uint8_t>(sizeof(pool) - 1);
    const int16_t reveal = static_cast<int16_t>(tick / 2);
    int16_t gi = 0;
    for (uint8_t li = 0; li < n; li++) {
      const std::string &line = this->pixel_lines_[li];
      const uint8_t len = static_cast<uint8_t>(std::min<size_t>(line.size(), 6));
      const int16_t x0 = static_cast<int16_t>((32 - len * 5 + 1) / 2);
      for (uint8_t k = 0; k < len; k++, gi++) {
        char c = line[k];
        if (gi >= reveal)
          c = pool[(tick * 7 + gi * 13 + (tick >> 2)) % pool_len];
        this->pixel_draw_char_(c, static_cast<int16_t>(x0 + k * 5), static_cast<int16_t>(y0 + li * 6), r, g, b);
      }
    }
    return;
  }

  // 3 Welle
  int16_t gi = 0;
  for (uint8_t li = 0; li < n; li++) {
    const std::string &line = this->pixel_lines_[li];
    const uint8_t len = static_cast<uint8_t>(std::min<size_t>(line.size(), 6));
    const int16_t x0 = static_cast<int16_t>((32 - len * 5 + 1) / 2);
    for (uint8_t k = 0; k < len; k++, gi++) {
      const int16_t off = static_cast<int16_t>(lroundf(2.5f * sinf(static_cast<float>(tick + gi) * 0.55f)));
      this->pixel_draw_char_(line[k], static_cast<int16_t>(x0 + k * 5), static_cast<int16_t>(y0 + li * 6 + off), r, g, b);
    }
  }
}

// target_ -> Panel: Differenz zur zuletzt gesendeten frame_ als 05 01-Befehle
void IDotMatrix::pixel_commit_() {
  if (!this->frame_valid_)
    this->pixel_clear_enqueue_();
  const uint32_t changed = this->pixel_diff_enqueue_();
  ESP_LOGI(TAG, "Pixelbild: %u Pixel geändert, %u Schreibvorgänge in der Warteschlange", changed,
           static_cast<unsigned>(this->queue_.size()));
}

void IDotMatrix::pump_pixel_fx_() {
  if (this->render_mode_ != 1 || this->mal_active_ || !this->resend_ || !this->queue_.empty())
    return;
  const uint8_t ex = this->pixel_extra_;
  const uint8_t fx = this->mode_;
  if ((ex == 0 && (fx == 0 || fx > 6)) || this->pixel_lines_.empty())
    return;
  // Tempo 0..100 -> Takt in ms (Laufschrift 1 Pixel je Takt)
  uint32_t interval;
  if (ex != 0)
    interval = 150 > this->speed_ ? 150 - this->speed_ : 30;
  else if (fx == 5 || fx == 6)
    interval = 420 > 2 * this->speed_ ? 420 - 2 * this->speed_ : 150;
  else
    interval = 240 > 2 * this->speed_ ? 240 - 2 * this->speed_ : 30;
  const uint32_t now = millis();
  if (now - this->pixel_fx_last_ms_ < interval)
    return;
  this->pixel_fx_last_ms_ = now;
  if (ex == 1) {
    this->pixel_fx_pos_ = static_cast<int16_t>((this->pixel_fx_pos_ + 1) % 200);
  } else if (ex == 2) {
    int16_t total = 0;
    const uint8_t n = this->pixel_lines_.size() > 5 ? 5 : static_cast<uint8_t>(this->pixel_lines_.size());
    for (uint8_t li = 0; li < n; li++)
      total += static_cast<int16_t>(std::min<size_t>(this->pixel_lines_[li].size(), 6));
    const int16_t cycle = static_cast<int16_t>(total * 2 + 40);
    this->pixel_fx_pos_ = static_cast<int16_t>((this->pixel_fx_pos_ + 1) % cycle);
  } else if (ex == 3) {
    this->pixel_fx_pos_ = static_cast<int16_t>((this->pixel_fx_pos_ + 1) % 64);
  } else if (fx == 5) {
    this->pixel_fx_blink_ = !this->pixel_fx_blink_;
  } else if (fx == 6) {
    this->pixel_fx_pos_ = static_cast<int16_t>((this->pixel_fx_pos_ + 1) % 48);
  } else {
    const int16_t cycle = fx == 1 || fx == 2 ? static_cast<int16_t>(this->pixel_flat_.size() * 5 + 32)
                                             : static_cast<int16_t>(this->pixel_lines_.size() * 6 + 32);
    this->pixel_fx_pos_ = static_cast<int16_t>((this->pixel_fx_pos_ + 1) % cycle);
  }
  this->pixel_render_fx_();
  this->pixel_commit_();
}

size_t IDotMatrix::pixel_max_pixels_() const {
  size_t n = 1;
  if (this->mtu_ > 12)
    n = (static_cast<size_t>(this->mtu_) - 10) / 2;  // Kopf 4 + 3 Farbbytes + 2 Byte je Pixel, ein Schreibvorgang
  if (n > 255)
    n = 255;  // Protokollgrenze
  return n;
}

void IDotMatrix::pixel_enqueue_pixels_(uint8_t r, uint8_t g, uint8_t b, const std::vector<uint8_t> &coords) {
  const size_t max_px = this->pixel_max_pixels_();
  const size_t count = coords.size() / 2;
  for (size_t start = 0; start < count; start += max_px) {
    const size_t end = std::min(count, start + max_px);
    std::vector<uint8_t> payload;
    payload.reserve(4 + (end - start) * 2);
    payload.push_back(0x00);  // Zeichenmodus 0 = nicht spiegeln
    payload.push_back(r);
    payload.push_back(g);
    payload.push_back(b);
    for (size_t k = start; k < end; k++) {
      payload.push_back(coords[2 * k]);
      payload.push_back(coords[2 * k + 1]);
    }
    this->enqueue_raw_(command_(0x05, 0x01, payload));
  }
}

void IDotMatrix::pixel_clear_enqueue_() {
  std::vector<uint8_t> coords;
  coords.reserve(32 * 32 * 2);
  for (uint8_t y = 0; y < 32; y++) {
    for (uint8_t x = 0; x < 32; x++) {
      coords.push_back(x);
      coords.push_back(y);
    }
  }
  this->pixel_enqueue_pixels_(0, 0, 0, coords);
  memset(this->frame_, 0, sizeof(this->frame_));
  this->frame_valid_ = true;
}

uint32_t IDotMatrix::pixel_diff_enqueue_() {
  std::vector<uint8_t> bg, fg;
  uint32_t changed = 0;
  for (uint8_t y = 0; y < 32; y++) {
    for (uint8_t x = 0; x < 32; x++) {
      const size_t o = (static_cast<size_t>(y) * 32 + x) * 3;
      if (this->frame_[o] == this->target_[o] && this->frame_[o + 1] == this->target_[o + 1] &&
          this->frame_[o + 2] == this->target_[o + 2])
        continue;
      changed++;
      const bool black = (this->target_[o] | this->target_[o + 1] | this->target_[o + 2]) == 0;
      std::vector<uint8_t> &list = black ? bg : fg;
      list.push_back(x);
      list.push_back(y);
      this->frame_[o] = this->target_[o];
      this->frame_[o + 1] = this->target_[o + 1];
      this->frame_[o + 2] = this->target_[o + 2];
    }
  }
  if (!bg.empty())
    this->pixel_enqueue_pixels_(0, 0, 0, bg);
  if (!fg.empty())
    this->pixel_enqueue_pixels_(this->r_, this->g_, this->b_, fg);
  return changed;
}

// Wie pixel_diff_enqueue_(), aber jede Zielfarbe wird als eigene RGB-Gruppe
// uebertragen. So bleiben unterschiedliche Pixelfarben im Pixelmaler erhalten.
uint32_t IDotMatrix::pixel_diff_enqueue_rgb_() {
  std::map<uint32_t, std::vector<uint8_t>> groups;
  uint32_t changed = 0;
  for (uint16_t p = 0; p < 1024; p++) {
    const size_t o = static_cast<size_t>(p) * 3;
    if (this->frame_[o] == this->target_[o] && this->frame_[o + 1] == this->target_[o + 1] &&
        this->frame_[o + 2] == this->target_[o + 2])
      continue;
    changed++;
    const uint32_t key = (static_cast<uint32_t>(this->target_[o]) << 16) |
                         (static_cast<uint32_t>(this->target_[o + 1]) << 8) |
                         static_cast<uint32_t>(this->target_[o + 2]);
    auto &coords = groups[key];
    coords.push_back(static_cast<uint8_t>(p % 32));
    coords.push_back(static_cast<uint8_t>(p / 32));
    this->frame_[o] = this->target_[o];
    this->frame_[o + 1] = this->target_[o + 1];
    this->frame_[o + 2] = this->target_[o + 2];
  }
  for (const auto &entry : groups) {
    const uint32_t key = entry.first;
    this->pixel_enqueue_pixels_(static_cast<uint8_t>((key >> 16) & 0xFF),
                                static_cast<uint8_t>((key >> 8) & 0xFF),
                                static_cast<uint8_t>(key & 0xFF), entry.second);
  }
  return changed;
}

void IDotMatrix::pixel_enter_() {
  this->enqueue_raw_(command_(0x04, 0x01, {0x01}));  // Zeichenmodus betreten
  this->canvas_ = true;
  this->pixel_clear_enqueue_();
}

void IDotMatrix::pixel_leave_() {
  this->enqueue_raw_(command_(0x04, 0x01, {0x00}));  // Zeichenmodus verlassen
  this->canvas_ = false;
  this->frame_valid_ = false;
  if (!this->text_.empty())
    this->enqueue_raw_(this->build_text_packet_(this->text_));
}

// ---------------------------------------------------------------------------
// Malmodus: 32x32-Bild vom Browser (/mal/set) aufs Panel
// ---------------------------------------------------------------------------

static constexpr size_t PIXELMALER_CHUNK_SIZE = 128;
static constexpr uint8_t PIXELMALER_CHUNK_COUNT = 8;
// Index 0 ist der leere Pixel. Die Reihenfolge muss zur COLORS-Liste der
// Pixelmaler-Seite passen.
static constexpr uint8_t PIXELMALER_PALETTE[9][3] = {
    {0, 0, 0},       {255, 255, 255}, {255, 59, 48},  {255, 149, 0},  {255, 214, 10},
    {52, 199, 89},   {0, 229, 255},   {10, 132, 255}, {191, 90, 242},
};

void IDotMatrix::pixel_render_bitmap_() {
  memset(this->target_, 0, sizeof(this->target_));
  if (this->mal_color_valid_) {
    for (uint16_t p = 0; p < 1024; p++) {
      const uint8_t color = this->mal_colors_[p];
      if (color == 0 || color > 8)
        continue;
      const size_t o = static_cast<size_t>(p) * 3;
      this->target_[o] = PIXELMALER_PALETTE[color][0];
      this->target_[o + 1] = PIXELMALER_PALETTE[color][1];
      this->target_[o + 2] = PIXELMALER_PALETTE[color][2];
    }
    return;
  }
  const uint8_t r = this->r_, g = this->g_, b = this->b_;
  for (uint16_t p = 0; p < 1024; p++) {
    if (!((this->mal_bits_[p >> 3] >> (p & 7)) & 0x01))
      continue;
    const size_t o = static_cast<size_t>(p) * 3;
    this->target_[o] = r;
    this->target_[o + 1] = g;
    this->target_[o + 2] = b;
  }
}

void IDotMatrix::apply_bitmap_(const uint8_t *bits, bool has_col, uint8_t r, uint8_t g, uint8_t b) {
  this->mal_color_valid_ = false;
  this->mal_color_receiving_ = false;
  this->mal_color_chunks_ = 0;
  memcpy(this->mal_bits_, bits, sizeof(this->mal_bits_));
  this->mal_valid_ = true;
  this->mal_active_ = true;
  this->anim_playing_ = false;  // Einzelbild: die Animation haelt an
  this->pixel_wanted_valid_ = false;  // gemaltes Bild schlaegt alten Pixel-Text
  if (has_col)
    this->set_color(r, g, b);
  this->mal_wanted_ = true;
  ESP_LOGI(TAG, "Malbild empfangen (%s)", has_col ? "mit Farbe" : "Farbe wie eingestellt");
  if (this->connected_ && !this->canvas_)
    this->pixel_enter_();  // Zeichenmodus betreten, danach zeichnet loop() das Bild
}

void IDotMatrix::apply_pixelmaler_chunk_(uint8_t index, const uint8_t *colors, bool last) {
  if (index >= PIXELMALER_CHUNK_COUNT)
    return;
  if (index == 0) {
    this->mal_color_receiving_ = true;
    this->mal_color_chunks_ = 0;
    this->mal_color_valid_ = false;
    this->mal_wanted_ = false;
  }
  if (!this->mal_color_receiving_)
    return;
  memcpy(this->mal_colors_ + static_cast<size_t>(index) * PIXELMALER_CHUNK_SIZE, colors, PIXELMALER_CHUNK_SIZE);
  this->mal_color_chunks_ |= static_cast<uint8_t>(1u << index);
  if (!last)
    return;
  this->mal_color_receiving_ = false;
  if (this->mal_color_chunks_ != 0xFF) {
    ESP_LOGW(TAG, "Pixelmaler-Bild unvollstaendig empfangen");
    this->mal_active_ = false;
    this->mal_wanted_ = false;
    return;
  }
  this->mal_color_valid_ = true;
  this->mal_valid_ = true;
  this->mal_active_ = true;
  this->mal_wanted_ = true;
  this->anim_playing_ = false;
  this->pixel_wanted_valid_ = false;
  ESP_LOGI(TAG, "Pixelmaler-Bild empfangen (8 Teile, RGB je Pixel)");
  if (this->connected_ && !this->canvas_)
    this->pixel_enter_();
}

void IDotMatrix::anim_show_(uint8_t index) {
  if (index >= this->anim_count_)
    return;
  this->anim_index_ = index;
  this->mal_color_valid_ = false;
  this->mal_color_receiving_ = false;
  this->mal_color_chunks_ = 0;
  memcpy(this->mal_bits_, this->anim_[index], sizeof(this->mal_bits_));
  this->mal_valid_ = true;
  this->mal_active_ = true;
  this->pixel_wanted_valid_ = false;
  this->mal_wanted_ = true;
  this->anim_last_ms_ = millis();
  if (this->connected_ && !this->canvas_)
    this->pixel_enter_();
}

// Animation weiterschalten: erst wenn alle Schreibvorgaenge des vorigen Bildes
// raus sind, damit die Warteschlange nicht unbegrenzt waechst und die
// differentiellen Pixel-Kommandos (pixel_diff_enqueue_) sauber bleiben.
void IDotMatrix::pump_animation_() {
  if (!this->anim_playing_ || this->anim_count_ < 2 || !this->mal_active_ || !this->resend_ ||
      !this->queue_.empty())
    return;
  const uint32_t now = millis();
  const uint32_t fps = this->anim_fps_ == 0 ? 1 : this->anim_fps_;
  if (now - this->anim_last_ms_ < 1000u / fps)
    return;
  this->anim_last_ms_ = now;
  this->anim_show_(static_cast<uint8_t>((this->anim_index_ + 1) % this->anim_count_));
}

// Prozent-Dekodierung (%XX) fuer Text aus der App. arg() dekodiert je nach
// ESPHome-Version schon selbst — dann gibt es kein '%' mehr und das hier ist
// ein No-op. '+' wird absichtlich nicht angefasst.
static std::string pct_decode_(const std::string &in) {
  auto hx = [](char c) -> int {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    return -1;
  };
  std::string out;
  out.reserve(in.size());
  for (size_t i = 0; i < in.size(); i++) {
    if (in[i] == '%' && i + 2 < in.size() && hx(in[i + 1]) >= 0 && hx(in[i + 2]) >= 0) {
      out.push_back(static_cast<char>(hx(in[i + 1]) * 16 + hx(in[i + 2])));
      i += 2;
    } else {
      out.push_back(in[i]);
    }
  }
  return out;
}

bool IDotMatrix::canHandle(AsyncWebServerRequest *request) const {
  char url_buf[AsyncWebServerRequest::URL_BUF_SIZE];
  const auto url = request->url_to(url_buf);
  return url == "/" || url == "/mal" || url == "/app" || url == "/pixelmaler" || url == "/pixelmaler2" || url == "/pixelmaler/set" ||
         url == "/api/state" ||
         url == "/api/text" || url == "/api/bright" || url == "/api/order" || url == "/api/screen" ||
         url == "/api/style" || url == "/api/panel" || url == "/scratch" || url == "/scratch/extension.js" ||
         url == "/mal/set" || url == "/mal/status" || url == "/mal/frame" || url == "/mal/anim";
}

void IDotMatrix::handleRequest(AsyncWebServerRequest *request) {
  char url_buf[AsyncWebServerRequest::URL_BUF_SIZE];
  const auto url = request->url_to(url_buf);

  if (request->method() == HTTP_OPTIONS) {
    // CORS-Vorabfrage (z. B. von TurboWarp) fuer alle unsere Routen beantworten
    auto *resp = request->beginResponse(204, "text/plain");
    resp->addHeader("Access-Control-Allow-Origin", "*");
    resp->addHeader("Access-Control-Allow-Methods", "GET, POST, OPTIONS");
    resp->addHeader("Access-Control-Allow-Headers", "*");
    resp->addHeader("Access-Control-Allow-Private-Network", "true");
    request->send(resp);
    return;
  }
  if (url == "/pixelmaler") {
    auto *resp = request->beginResponse(200, "text/html; charset=utf-8",
                                        reinterpret_cast<const uint8_t *>(PIXELMALER_HTML), PIXELMALER_HTML_SIZE);
    resp->addHeader("Cache-Control", "no-store");
    request->send(resp);
    return;
  }
  if (url == "/pixelmaler2") {
    auto *resp = request->beginResponse(200, "text/html; charset=utf-8",
                                        reinterpret_cast<const uint8_t *>(PIXELMALER2_HTML), PIXELMALER2_HTML_SIZE);
    resp->addHeader("Cache-Control", "no-store");
    request->send(resp);
    return;
  }
  if (url == "/" || url == "/mal" || url == "/app") {
    auto *resp = request->beginResponse(200, "text/html; charset=utf-8",
                                        reinterpret_cast<const uint8_t *>(MALMODUS_HTML), MALMODUS_HTML_SIZE);
    // Seite nicht zwischenspeichern: sonst zeigt der Browser nach einem Update
    // noch die alte Oberflaeche (und damit alte Optionen).
    resp->addHeader("Cache-Control", "no-store");
    request->send(resp);
    return;
  }
  if (url == "/scratch" || url == "/scratch/extension.js") {
    // Anleitung und Scratch-Erweiterung fuer TurboWarp (aus dem Panel geladen)
    const bool js = url != "/scratch";
    auto *resp = js ? request->beginResponse(200, "text/javascript; charset=utf-8",
                                             reinterpret_cast<const uint8_t *>(SCRATCH_EXT_JS), SCRATCH_EXT_JS_SIZE)
                    : request->beginResponse(200, "text/html; charset=utf-8",
                                             reinterpret_cast<const uint8_t *>(SCRATCH_INFO_HTML),
                                             SCRATCH_INFO_HTML_SIZE);
    resp->addHeader("Cache-Control", "no-store");
    request->send(resp);
    return;
  }
  if (url == "/api/state") {
    char head[320];
    const std::string mac = this->panel_mac_ != 0 ? format_mac_(this->panel_mac_) : std::string();
    snprintf(head, sizeof(head),
             "kind=idotmatrix\nw=32\nh=32\nconn=%u\nrender=%u\nmode=%u\nspeed=%u\nbright=%u\n"
             "r=%u\ng=%u\nb=%u\nframes=%u\nfps=%u\nplay=%u\nidx=%u\neq=1\nfx=%u\n"
             "font=%u\nsize=%u\ncmode=%u\nscreen=%u\nmac=%s\nshow=%s\n",
             this->connected_ ? 1u : 0u, static_cast<unsigned>(this->render_mode_), static_cast<unsigned>(this->mode_),
             static_cast<unsigned>(this->speed_), static_cast<unsigned>(this->brightness_), this->r_, this->g_, this->b_,
             static_cast<unsigned>(this->anim_count_), static_cast<unsigned>(this->anim_fps_),
             this->anim_playing_ ? 1u : 0u, static_cast<unsigned>(this->anim_index_),
             static_cast<unsigned>(this->pixel_extra_), static_cast<unsigned>(this->font_),
             this->text_cell_ >= 32 ? 1u : 0u, static_cast<unsigned>(this->color_mode_),
             this->screen_ ? 1u : 0u, mac.c_str(), this->mal_active_ ? "anim" : "text");
    // Text als letzte Zeile und roh (set_text entfernt Zeilenumbrueche)
    std::string body = head;
    body += "text=";
    body += this->text_;
    body += "\n";
    request->send(200, "text/plain", body.c_str());
    return;
  }
  if (url == "/api/text") {
    std::string text = request->hasArg("t") ? pct_decode_(request->arg("t")) : this->text_;
    const bool has_render = request->hasArg("render");
    const bool has_mode = request->hasArg("mode");
    const bool has_speed = request->hasArg("speed");
    const bool has_col = request->hasArg("r") && request->hasArg("g") && request->hasArg("b");
    const bool has_cmode = request->hasArg("cmode");
    const long render = has_render ? strtol(request->arg("render").c_str(), nullptr, 10) : -1;
    long mode = has_mode ? strtol(request->arg("mode").c_str(), nullptr, 10) : -1;
    const long speed = has_speed ? strtol(request->arg("speed").c_str(), nullptr, 10) : -1;
    const long cmode = has_cmode ? strtol(request->arg("cmode").c_str(), nullptr, 10) : -1;
    uint8_t r = 255, g = 255, b = 255;
    if (has_col) {
      r = static_cast<uint8_t>(strtol(request->arg("r").c_str(), nullptr, 10) & 0xFF);
      g = static_cast<uint8_t>(strtol(request->arg("g").c_str(), nullptr, 10) & 0xFF);
      b = static_cast<uint8_t>(strtol(request->arg("b").c_str(), nullptr, 10) & 0xFF);
    }
    if (render > 1 || mode > 11 || speed > 100 || text.size() > 500 || (has_cmode && (cmode < 0 || cmode > 5))) {
      request->send(400, "text/plain", "Wert ungueltig");
      return;
    }
    // 9..11 sind Pixel-Zusatz-Effekte (Federn, Entschluesseln, Welle):
    // im klassischen Modus und fuer Tetris/Fuellen im Pixelmodus auf 0 legen
    if (mode > 8 && render == 0)
      mode = 0;
    if (render == 1 && (mode == 7 || mode == 8))
      mode = 0;
    this->defer([this, text, render, mode, speed, has_col, has_cmode, r, g, b, cmode]() {
      if (render >= 0)
        this->set_render_mode_index(static_cast<uint8_t>(render));
      if (has_cmode)
        this->set_text_color_mode_index(static_cast<uint8_t>(cmode));
      if (has_col) {
        // Farbe aus der App soll in beiden Modi gelten -> Farbmodus "Eigene Farbe",
        // ausser die App hat einen anderen Farbmodus mitgeschickt.
        if (!has_cmode)
          this->set_text_color_mode_index(1);
        this->set_color(r, g, b);
      }
      if (mode >= 0) {
        this->set_text_mode_index(static_cast<uint8_t>(mode > 8 ? 0 : mode));
        this->set_pixel_extra(static_cast<uint8_t>(mode > 8 ? mode - 8 : 0));
      }
      if (speed >= 0)
        this->set_text_speed_value(static_cast<float>(speed));
      this->set_text(text);
    });
    request->send(200, "text/plain", "ok");
    return;
  }
  if (url == "/api/order") {
    // REST fuer Meldungen im Auftragsformat des Spieler-Dienstes:
    //   <farbe>|<nr>|<text>      (wie GET /v1/players/<key>/display)
    // farbe: g = gruen (Join), r = rot (Leave), d = orange (Tod),
    //        b = Regenbogen, w = weiss (auch alles Unbekannte).
    // Grundsatz: nur ein *neuer* Auftrag (<nr> groesser/anders) wird gesendet.
    const std::string line = request->hasArg("line") ? pct_decode_(request->arg("line")) : std::string();
    const size_t p1 = line.find('|');
    const size_t p2 = (p1 == std::string::npos) ? std::string::npos : line.find('|', p1 + 1);
    if (line.size() < 4 || p1 != 1 || p2 == std::string::npos || p2 <= 2) {
      request->send(400, "text/plain", "line=<farbe>|<nr>|<text>");
      return;
    }
    const char farbe = line[0];
    const long nr = strtol(line.substr(2, p2 - 2).c_str(), nullptr, 10);
    const std::string text = line.substr(p2 + 1);
    if (strchr("grdbw", farbe) == nullptr || text.empty() || text.size() > 500) {
      request->send(400, "text/plain", "farbe (g r d b w), text fehlt oder zu lang");
      return;
    }
    if (nr == this->order_seq_) {
      request->send(200, "text/plain", "unveraendert");
      return;
    }
    this->order_seq_ = nr;
    const bool rainbow = farbe == 'b';
    uint8_t r = 255, g = 255, b = 255;
    if (farbe == 'g') {
      r = 0;
      g = 255;
      b = 0;
    } else if (farbe == 'r') {
      r = 255;
      g = 0;
      b = 0;
    } else if (farbe == 'd') {
      r = 255;
      g = 140;
      b = 0;
    }
    this->defer([this, text, r, g, b, rainbow]() {
      this->set_render_mode_index(0);  // klassischer Text; beendet auch den Malmodus
      this->set_pixel_extra(0);
      this->set_text_mode_index(1);    // Laufschrift
      if (rainbow) {
        this->set_text_color_mode_index(2);  // Regenbogen-Verlauf
      } else {
        this->set_text_color_mode_index(1);  // eigene Farbe
        this->set_color(r, g, b);
      }
      this->set_text(text);
    });
    request->send(200, "text/plain", "ok");
    return;
  }
  if (url == "/api/bright") {
    if (!request->hasArg("b")) {
      request->send(400, "text/plain", "b fehlt");
      return;
    }
    const long v = strtol(request->arg("b").c_str(), nullptr, 10);
    const float pct = static_cast<float>(v < 5 ? 5 : (v > 100 ? 100 : v));
    this->defer([this, pct]() { this->set_brightness(pct); });
    request->send(200, "text/plain", "ok");
    return;
  }
  if (url == "/api/screen") {
    if (!request->hasArg("on")) {
      request->send(400, "text/plain", "on=0|1");
      return;
    }
    const bool on = strtol(request->arg("on").c_str(), nullptr, 10) != 0;
    this->defer([this, on]() { this->set_screen(on); });
    request->send(200, "text/plain", "ok");
    return;
  }
  if (url == "/api/style") {
    // Schriftart, Schriftgroesse und Farbmodus des klassischen Textes
    const bool has_font = request->hasArg("font");
    const bool has_size = request->hasArg("size");
    const bool has_cmode = request->hasArg("cmode");
    const long font = has_font ? strtol(request->arg("font").c_str(), nullptr, 10) : -1;
    const long size = has_size ? strtol(request->arg("size").c_str(), nullptr, 10) : -1;
    const long cmode = has_cmode ? strtol(request->arg("cmode").c_str(), nullptr, 10) : -1;
    if ((has_font && (font < 0 || font > 4)) || (has_size && (size < 0 || size > 1)) ||
        (has_cmode && (cmode < 0 || cmode > 5))) {
      request->send(400, "text/plain", "font 0-4, size 0-1, cmode 0-5");
      return;
    }
    this->defer([this, font, size, cmode]() {
      if (font >= 0)
        this->set_font_index(static_cast<uint8_t>(font));
      if (size >= 0)
        this->set_text_size_index(static_cast<uint8_t>(size));
      if (cmode >= 0)
        this->set_text_color_mode_index(static_cast<uint8_t>(cmode));
    });
    request->send(200, "text/plain", "ok");
    return;
  }
  if (url == "/api/panel") {
    // Panel-Adresse (BLE-MAC) setzen: /api/panel?mac=AA:BB:CC:DD:EE:FF
    const std::string mac = request->hasArg("mac") ? pct_decode_(request->arg("mac")) : std::string();
    bool ok = mac.size() == 17;
    for (size_t i = 0; ok && i < mac.size(); i++) {
      const char c = mac[i];
      if (i % 3 == 2) {
        ok = c == ':';
      } else {
        ok = (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F');
      }
    }
    if (!ok) {
      request->send(400, "text/plain", "mac=AA:BB:CC:DD:EE:FF");
      return;
    }
    this->defer([this, mac]() { this->set_panel_mac(mac); });
    request->send(200, "text/plain", "ok");
    return;
  }
  if (url == "/pixelmaler/set") {
    if (!request->hasArg("i") || !request->hasArg("v")) {
      request->send(400, "text/plain", "Teilnummer oder Bilddaten fehlen");
      return;
    }
    const long idx = strtol(request->arg("i").c_str(), nullptr, 10);
    uint8_t colors[PIXELMALER_CHUNK_SIZE];
    if (idx < 0 || idx >= PIXELMALER_CHUNK_COUNT ||
        base64_decode(request->arg("v"), colors, sizeof(colors)) != sizeof(colors)) {
      request->send(400, "text/plain", "Teilnummer oder Bilddaten ungueltig (erwartet 128 Byte, Base64)");
      return;
    }
    for (size_t i = 0; i < sizeof(colors); i++) {
      if (colors[i] > 8) {
        request->send(400, "text/plain", "Unbekannter Farbindex (erwartet 0 bis 8)");
        return;
      }
    }
    const bool last = request->hasArg("last") && request->arg("last") == "1";
    std::array<uint8_t, PIXELMALER_CHUNK_SIZE> copy;
    memcpy(copy.data(), colors, sizeof(colors));
    this->defer([this, idx, copy, last]() {
      this->apply_pixelmaler_chunk_(static_cast<uint8_t>(idx), copy.data(), last);
    });
    request->send(200, "text/plain", "ok");
    return;
  }
  if (url == "/mal/status") {
    // "verbunden spielt Bild BilderProSekunde Bilder" - die Seite zeigt damit den echten Zustand
    char buf[40];
    snprintf(buf, sizeof(buf), "%u %u %u %u %u", this->connected_ ? 1u : 0u, this->anim_playing_ ? 1u : 0u,
             static_cast<unsigned>(this->anim_index_), static_cast<unsigned>(this->anim_fps_),
             static_cast<unsigned>(this->anim_count_));
    request->send(200, "text/plain", buf);
    return;
  }
  if (url == "/mal/frame") {
    if (!request->hasArg("i") || !request->hasArg("v")) {
      request->send(400, "text/plain", "Bildnummer oder Bilddaten fehlen");
      return;
    }
    const long idx = strtol(request->arg("i").c_str(), nullptr, 10);
    uint8_t bits[128];
    if (idx < 0 || idx >= ANIM_MAX_FRAMES || base64_decode(request->arg("v"), bits, sizeof(bits)) != sizeof(bits)) {
      request->send(400, "text/plain", "Bildnummer oder Bilddaten ungueltig");
      return;
    }
    std::array<uint8_t, 128> copy;
    memcpy(copy.data(), bits, sizeof(bits));
    this->defer([this, idx, copy]() {
      memcpy(this->anim_[idx], copy.data(), sizeof(this->anim_[idx]));
      if (idx + 1 > this->anim_count_)
        this->anim_count_ = static_cast<uint8_t>(idx + 1);
      ESP_LOGD(TAG, "Animationsbild %d gespeichert", static_cast<int>(idx));
    });
    request->send(200, "text/plain", "ok");
    return;
  }
  if (url == "/mal/anim") {
    const long n = request->hasArg("n") ? strtol(request->arg("n").c_str(), nullptr, 10) : 0;
    long fps = request->hasArg("fps") ? strtol(request->arg("fps").c_str(), nullptr, 10) : 8;
    long idx = request->hasArg("i") ? strtol(request->arg("i").c_str(), nullptr, 10) : 0;
    const bool play = request->hasArg("play") && request->arg("play") == "1";
    if (n < 1 || n > ANIM_MAX_FRAMES) {
      request->send(400, "text/plain", "Bildanzahl ungueltig (1-16)");
      return;
    }
    if (fps < 1)
      fps = 1;
    if (fps > 20)
      fps = 20;
    if (idx < 0 || idx >= n)
      idx = 0;
    const bool has_col = request->hasArg("r") && request->hasArg("g") && request->hasArg("b");
    uint8_t r = 255, g = 255, b = 255;
    if (has_col) {
      r = static_cast<uint8_t>(strtol(request->arg("r").c_str(), nullptr, 10) & 0xFF);
      g = static_cast<uint8_t>(strtol(request->arg("g").c_str(), nullptr, 10) & 0xFF);
      b = static_cast<uint8_t>(strtol(request->arg("b").c_str(), nullptr, 10) & 0xFF);
    }
    this->defer([this, n, fps, idx, play, has_col, r, g, b]() {
      this->anim_count_ = static_cast<uint8_t>(n);
      this->anim_fps_ = static_cast<uint8_t>(fps);
      if (has_col)
        this->set_color(r, g, b);
      this->anim_playing_ = play && n > 1;
      this->anim_show_(static_cast<uint8_t>(idx));
      ESP_LOGI(TAG, "Animation: %d Bilder, %d Bilder/s, %s, Bild %d", static_cast<int>(n), static_cast<int>(fps),
               this->anim_playing_ ? "spielt" : "steht", static_cast<int>(idx));
    });
    request->send(200, "text/plain", "ok");
    return;
  }
  if (url == "/mal/set") {
    if (!request->hasArg("v")) {
      request->send(400, "text/plain", "Bilddaten fehlen");
      return;
    }
    uint8_t bits[128];
    if (base64_decode(request->arg("v"), bits, sizeof(bits)) != sizeof(bits)) {
      request->send(400, "text/plain", "Bilddaten unlesbar (erwartet 128 Byte, Base64)");
      return;
    }
    const bool has_col = request->hasArg("r") && request->hasArg("g") && request->hasArg("b");
    uint8_t r = 255, g = 255, b = 255;
    if (has_col) {
      r = static_cast<uint8_t>(strtol(request->arg("r").c_str(), nullptr, 10) & 0xFF);
      g = static_cast<uint8_t>(strtol(request->arg("g").c_str(), nullptr, 10) & 0xFF);
      b = static_cast<uint8_t>(strtol(request->arg("b").c_str(), nullptr, 10) & 0xFF);
    }
    // Der Handler laeuft im HTTP-Task: Puffer kopieren und im Hauptloop anwenden.
    std::array<uint8_t, 128> copy;
    memcpy(copy.data(), bits, sizeof(bits));
    this->defer([this, copy, has_col, r, g, b]() { this->apply_bitmap_(copy.data(), has_col, r, g, b); });
    request->send(200, "text/plain", "ok");
    return;
  }
  request->send(404);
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

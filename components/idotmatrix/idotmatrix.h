#pragma once

// iDotMatrix-Unterstuetzung fuer die DonKracho-Komponente (BLE-LED-Matrix).
//
// BLE-Dienst 0x00FA (000000fa-0000-1000-8000-00805f9b34fb), Schreiben 0xFA02,
// Melden 0xFA03. Die Befehle sind das iDotMatrix-Protokoll.
// Aufbau der Textnachricht und CRC32 nach der oeffentlichen Protokolldoku
// (8none1/idotmatrix, markusressel/idotmatrix-api-client, Wolphwood/
// js-idotmatrix-library):
//   16 Byte Kopf | 14 Byte Text-Metadaten | je Zeichen 4 Trennbytes + Bitmap
//   Kopf: [0..1] Gesamtlaenge LE, [2]=3, [5..8] Nutzlaenge LE (32 bit),
//         [9..12] CRC32 der Nutzdaten LE, [15]=0x0C
//   Metadaten: [0..1] Zeichenzahl LE, [2]=0, [3]=1, [4] Textmodus,
//              [5] Tempo, [6] Farbmodus, [7..9] RGB, [10] Hintergrundmodus,
//              [11..13] Hintergrund-RGB
//   Bitmap je Zeichen: Trennbyte 0x02 (8x16-Zelle) bzw. 0x05 (16x32-Zelle),
//              danach 0xFF 0xFF 0xFF und die Pixel zeilenweise, Bit 0 = links.

#include <cstdint>
#include <deque>
#include <string>
#include <vector>

#include <esp_gattc_api.h>

#include "esphome/components/ble_client/ble_client.h"
#include "esphome/components/esp32_ble_tracker/esp32_ble_tracker.h"
#include "esphome/components/light/light_output.h"
#include "esphome/components/light/light_state.h"
#include "esphome/components/number/number.h"
#include "esphome/components/select/select.h"
#include "esphome/components/switch/switch.h"
#include "esphome/components/text/text.h"
#include "esphome/components/web_server_base/web_server_base.h"
#include "esphome/core/component.h"
#include "esphome/core/hal.h"
#include "esphome/core/helpers.h"
#include "esphome/core/log.h"
#include "esphome/core/preferences.h"

namespace esphome {
namespace idotmatrix {

static const char *const TAG = "idotmatrix";

class IDotMatrix;

// Text-Entitaet fuer die BLE-Adresse des Panels (z. B. AA:BB:CC:DD:EE:FF).
// Wird zur Laufzeit ausgewertet, in den Preferences gespeichert und an den
// ble_client weitergereicht – dadurch passt eine Firmware fuer alle Panels.
class MacAddressText : public text::Text, public Parented<IDotMatrix> {
 public:
  void control(const std::string &value) override;
};

class IDotMatrix : public Component, public ble_client::BLEClientNode, public light::LightOutput,
                   public AsyncWebHandler {
 public:
  void setup() override;
  void loop() override;
  void dump_config() override;

  // BLE
  void gattc_event_handler(esp_gattc_cb_event_t event, esp_gatt_if_t gattc_if,
                           esp_ble_gattc_cb_param_t *param) override;

  // Vorgaben aus __init__.py
  void set_text_cell(uint8_t cell) { this->text_cell_ = cell; }
  void set_text_speed(uint8_t speed) { this->speed_ = speed; }
  void set_text_mode(uint8_t mode) { this->mode_ = mode; }
  void set_text_color_mode(uint8_t mode) { this->color_mode_ = mode; }

  // Befehle, auch direkt aus Lambdas aufrufbar
  void set_text(const std::string &text);
  void set_text_speed_value(float speed);
  void set_text_mode_value(float mode);
  void set_text_color_mode_value(float mode);
  void set_text_mode_index(uint8_t index);
  void set_text_color_mode_index(uint8_t index);
  void set_text_mode_select(select::Select *s) { this->text_mode_select_ = s; }
  void set_text_color_mode_select(select::Select *s) { this->text_color_mode_select_ = s; }
  void set_font_index(uint8_t index);
  void set_text_size_index(uint8_t index);
  void set_font_select(select::Select *s) { this->font_select_ = s; }
  void set_text_size_select(select::Select *s) { this->text_size_select_ = s; }
  void set_render_mode_config(int mode) { this->render_mode_cfg_ = mode; }
  // Zusatz-Effekte fuer Pixel-Text (1 Federn, 2 Entschluesseln, 3 Welle); 0 = aus
  void set_pixel_extra(uint8_t extra) { this->pixel_extra_ = extra; }
  void set_render_mode_index(uint8_t index);
  void set_render_mode_select(select::Select *s) { this->render_mode_select_ = s; }
  void set_brightness(float percent);
  void set_screen(bool on);
  void set_color(uint8_t r, uint8_t g, uint8_t b);
  void refresh() { this->set_text(this->text_); }

  // Panel-Adresse zur Laufzeit (leer/00:..00 = noch nicht gesetzt)
  void set_panel_mac(const std::string &mac);
  uint64_t panel_mac() const { return this->panel_mac_; }
  void set_mac_text(MacAddressText *t) { this->mac_text_ = t; }

  // Malmodus: /mal und /mal/set (32x32, 1 Bit je Pixel) sowie Pixelmaler unter
  // /pixelmaler mit RGB-Farben je Pixel an /pixelmaler/set.
  void set_web_server_base(web_server_base::WebServerBase *base) { this->web_base_ = base; }
  bool canHandle(AsyncWebServerRequest *request) const override;
  void handleRequest(AsyncWebServerRequest *request) override;

  // light
  light::LightTraits get_traits() override;
  void write_state(light::LightState *state) override;

  bool is_connected() const { return this->connected_; }
  const std::string &text() const { return this->text_; }

 protected:
  static std::vector<uint8_t> command_(uint8_t opcode, uint8_t subcommand, const std::vector<uint8_t> &payload = {});
  std::vector<uint8_t> build_text_packet_(const std::string &text) const;
  static std::string sanitize_(const std::string &in);
  static void scale_row_8_to_16_(uint8_t row, uint8_t *out);
  const uint8_t *glyph_(char c) const;
  void enqueue_raw_(const std::vector<uint8_t> &data);
  void send_command_(const std::vector<uint8_t> &data);
  static bool parse_mac_(const std::string &in, uint64_t *out);
  static std::string format_mac_(uint64_t mac);

  // Pixel-Text-Modus: 32x32-Bild auf dem ESP32, nur geaenderte Pixel senden
  const uint8_t *pixel_glyph_(char c) const;
  void pixel_render_(const std::string &text);
  void pixel_render_fx_();
  void pixel_render_extra_();
  void pixel_commit_();
  void pixel_draw_char_(char c, int16_t x0, int16_t y0, uint8_t r, uint8_t g, uint8_t b);
  void pixel_draw_line_(const std::string &line, int16_t x0, int16_t y0, uint8_t r, uint8_t g, uint8_t b);
  void pump_pixel_fx_();
  void pixel_queue_update_(const std::string &text);
  void pixel_enter_();
  void pixel_leave_();
  void pixel_clear_enqueue_();
  uint32_t pixel_diff_enqueue_();
  uint32_t pixel_diff_enqueue_rgb_();
  size_t pixel_max_pixels_() const;
  void pixel_enqueue_pixels_(uint8_t r, uint8_t g, uint8_t b, const std::vector<uint8_t> &coords);
  void pixel_render_bitmap_();
  void apply_bitmap_(const uint8_t *bits, bool has_col, uint8_t r, uint8_t g, uint8_t b);
  void apply_pixelmaler_chunk_(uint8_t index, const uint8_t *colors, bool last);
  void anim_show_(uint8_t index);
  void pump_animation_();
  web_server_base::WebServerBase *web_base_{nullptr};

  uint16_t handle_{0};
  bool connected_{false};
  bool write_no_response_{true};
  uint16_t mtu_{23};
  uint32_t last_write_{0};
  uint32_t connected_at_{0};
  bool resend_{false};
  std::deque<std::vector<uint8_t>> queue_;

  std::string text_{};
  uint8_t text_cell_{16};  // 16 = 8x16-Zelle, 32 = 16x32-Zelle
  uint8_t mode_{1};        // 0 fest .. 8 filling; 1 = Laufschrift
  uint8_t speed_{80};      // 0..100
  uint8_t color_mode_{0};  // 0 weiss, 1 RGB, 2..5 Regenbogen-Varianten
  uint8_t font_{0};  // Index in FONTS[] (Schriftart)
  select::Select *text_mode_select_{nullptr};
  select::Select *text_color_mode_select_{nullptr};
  select::Select *font_select_{nullptr};
  select::Select *text_size_select_{nullptr};
  uint8_t render_mode_{0};   // 0 = klassisch (Panel-Text), 1 = Pixel-Text (3x5, 32x32)
  int render_mode_cfg_{-1};  // YAML-Vorgabe; -1 = gespeicherten Wert aus dem NVS nehmen
  ESPPreferenceObject render_pref_;
  select::Select *render_mode_select_{nullptr};
  bool render_sel_synced_{false};
  uint8_t frame_[32 * 32 * 3];   // Bildstand auf dem Panel
  uint8_t target_[32 * 32 * 3];  // naechstes Bild
  bool frame_valid_{false};
  // Malmodus: 32x32-Bitbild (1024 Bit = 128 Byte), wird in der Panel-Farbe gezeichnet
  uint8_t mal_bits_[128]{};
  // Pixelmaler: 1024 Palettenindizes, 0 = leer und 1..8 = eine RGB-Farbe.
  // Die acht 128-Byte-Teile werden erst nach vollstaendigem Empfang angezeigt.
  uint8_t mal_colors_[32 * 32]{};
  uint8_t mal_color_chunks_{0};
  bool mal_color_receiving_{false};
  bool mal_color_valid_{false};
  bool mal_valid_{false};
  bool mal_active_{false};
  bool mal_wanted_{false};
  bool canvas_{false};  // Zeichenmodus des Panels ist betreten
  // Animation: bis zu 16 Einzelbilder (je 128 Byte = 32x32 Bit) auf dem Geraet.
  // Das Abspielen macht der ESP32 selbst (nur geaenderte Pixel gehen ueber BLE).
  static constexpr uint8_t ANIM_MAX_FRAMES = 16;
  uint8_t anim_[ANIM_MAX_FRAMES][128]{};
  uint8_t anim_count_{0};
  uint8_t anim_fps_{8};
  uint8_t anim_index_{0};
  bool anim_playing_{false};
  uint32_t anim_last_ms_{0};
  std::string pixel_wanted_;
  bool pixel_wanted_valid_{false};
  // Pixel-Text-Animation (Textmodus 1..6: Laufschrift, rueckwaerts, hoch, runter,
  // blinken, pulsieren). Der Text wird in Zeilen umbrochen (pixel_lines_) und pro
  // Takt neu in target_ gezeichnet; pixel_fx_pos_ ist der Versatz in Pixeln.
  std::vector<std::string> pixel_lines_;
  std::string pixel_flat_;
  int16_t pixel_fx_pos_{0};
  uint32_t pixel_fx_last_ms_{0};
  bool pixel_fx_blink_{false};
  uint8_t pixel_extra_{0};  // 0 aus, 1 Federn, 2 Entschluesseln, 3 Welle (nur Pixel-Text)
  long order_seq_{-1};      // zuletzt angenommene Auftragsnummer von /api/order
  bool mode_sel_synced_{false};
  bool color_sel_synced_{false};
  bool font_sel_synced_{false};
  bool size_sel_synced_{false};
  uint8_t r_{255};
  uint8_t g_{255};
  uint8_t b_{255};
  uint8_t brightness_{100};
  bool screen_{true};

  uint64_t panel_mac_{0};
  bool mac_synced_{false};
  ESPPreferenceObject mac_pref_;
  MacAddressText *mac_text_{nullptr};

  esp32_ble_tracker::ESPBTUUID service_uuid_{esp32_ble_tracker::ESPBTUUID::from_raw("000000fa-0000-1000-8000-00805f9b34fb")};
  esp32_ble_tracker::ESPBTUUID write_uuid_{esp32_ble_tracker::ESPBTUUID::from_raw("0000fa02-0000-1000-8000-00805f9b34fb")};
  esp32_ble_tracker::ESPBTUUID notify_uuid_{esp32_ble_tracker::ESPBTUUID::from_raw("0000fa03-0000-1000-8000-00805f9b34fb")};
};

// Text-Entitaet: Wert = der Text, der laufen soll
class ShowText : public text::Text, public Parented<IDotMatrix> {
 public:
  void control(const std::string &value) override {
    this->publish_state(value);
    if (this->parent_ != nullptr)
      this->parent_->set_text(value);
  }
};

class BrightnessNumber : public number::Number, public Parented<IDotMatrix> {
 public:
  BrightnessNumber() = default;

 protected:
  void control(float value) override {
    if (this->parent_ != nullptr)
      this->parent_->set_brightness(value);
    this->publish_state(value);
  }
};

class TextSpeedNumber : public number::Number, public Parented<IDotMatrix> {
 public:
  TextSpeedNumber() = default;

 protected:
  void control(float value) override {
    if (this->parent_ != nullptr)
      this->parent_->set_text_speed_value(value);
    this->publish_state(value);
  }
};

class TextModeSelect : public select::Select, public Parented<IDotMatrix> {
 public:
  TextModeSelect() = default;

 protected:
  void control(size_t index) override {
    if (this->parent_ != nullptr)
      this->parent_->set_text_mode_index(static_cast<uint8_t>(index));
    this->publish_state(index);
  }
};

class TextColorModeSelect : public select::Select, public Parented<IDotMatrix> {
 public:
  TextColorModeSelect() = default;

 protected:
  void control(size_t index) override {
    if (this->parent_ != nullptr)
      this->parent_->set_text_color_mode_index(static_cast<uint8_t>(index));
    this->publish_state(index);
  }
};

class FontSelect : public select::Select, public Parented<IDotMatrix> {
 public:
  FontSelect() = default;

 protected:
  void control(size_t index) override {
    if (this->parent_ != nullptr)
      this->parent_->set_font_index(static_cast<uint8_t>(index));
    this->publish_state(index);
  }
};

class TextSizeSelect : public select::Select, public Parented<IDotMatrix> {
 public:
  TextSizeSelect() = default;

 protected:
  void control(size_t index) override {
    if (this->parent_ != nullptr)
      this->parent_->set_text_size_index(static_cast<uint8_t>(index));
    this->publish_state(index);
  }
};

class RenderModeSelect : public select::Select, public Parented<IDotMatrix> {
 public:
  RenderModeSelect() = default;

 protected:
  void control(size_t index) override {
    if (this->parent_ != nullptr)
      this->parent_->set_render_mode_index(static_cast<uint8_t>(index));
    this->publish_state(index);
  }
};

class ScreenSwitch : public switch_::Switch, public Parented<IDotMatrix> {
 public:
  ScreenSwitch() = default;

 protected:
  void write_state(bool state) override {
    if (this->parent_ != nullptr)
      this->parent_->set_screen(state);
    this->publish_state(state);
  }
};

inline void MacAddressText::control(const std::string &value) {
  if (this->parent_ != nullptr)
    this->parent_->set_panel_mac(value);
}

}  // namespace idotmatrix
}  // namespace esphome

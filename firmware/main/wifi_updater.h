// Wireless updates. One device shares: it makes a small Wi-Fi network of its own, with a page where
// a computer or phone can hand it a newer version. Other devices join that network and copy the
// version it is running. No home network and no internet are involved.
//
// Every version is signed. A device refuses anything not signed with the same key as the version
// it is already running.
#pragma once
#include "board.h"
#include "esp_http_server.h"
#include "platform.h"

class WifiUpdater : public rtp::Updater {
 public:
  explicit WifiUpdater(board::Battery& b) : battery_(b) {}
  void share() override;
  void get() override;
  void stop() override;
  State state() override { return state_; }
  int progress() override { return progress_; }

  static constexpr const char* kNetwork = "RepeatPattern-";
  static constexpr const char* kPassword = "sparkles";

 private:
  static void getTask(void* self);
  static esp_err_t onPage(httpd_req_t* r);
  static esp_err_t onVersion(httpd_req_t* r);
  static esp_err_t onFirmware(httpd_req_t* r);
  static esp_err_t onUpload(httpd_req_t* r);
  bool wifiOn(bool ap);
  bool enoughPower();
  bool visit();  // one attempt; true when there is nothing left to do

  board::Battery& battery_;
  volatile State state_ = State::Off;
  volatile int progress_ = 0;
  volatile bool quit_ = false, running_ = false;
  bool wifi_ = false;
  httpd_handle_t server_ = nullptr;
};

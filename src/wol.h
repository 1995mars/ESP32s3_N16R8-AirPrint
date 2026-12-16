// Wake-on-LAN: magic packet on the local network, ping to see whether the computer is up.
#pragma once
#include <stdbool.h>
#include <stdint.h>

#include "esp_err.h"

// broadcast of the station's subnet and 255.255.255.255, UDP port 9, 3 rounds 100 ms apart
esp_err_t wol_send(const uint8_t mac[6]);
// the first computer of the list (the board's button); ESP_ERR_INVALID_STATE when the list is empty
esp_err_t wol_send_first(void);
// one ICMP echo; true when the host answered within timeout_ms
bool wol_ping(const char *ip, int timeout_ms);
// background check of the saved computers' IPs every 15 s (for the web page)
void wol_monitor_start(void);
// the list changed: check now
void wol_monitor_refresh(void);
// by "AA:BB:CC:DD:EE:FF"; -1: unknown (not checked yet), 0: off, 1: on
int wol_pc_state(const char *mac);

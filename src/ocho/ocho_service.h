#pragma once

#include <ocho_core.h>
#include <string>

// Device-side Ocho service: persistence (LittleFS /ocho.txt), event intake, trusted clock, animation.
namespace ocho_svc {

void begin();                // loads /ocho.txt from LittleFS (default state + "[ocho] reset" on failure)
void award(ocho::Event);     // == ocho::post; no I/O, no allocation, safe from any task / callback
void update();               // UI loop: drain, apply, tick, choose anim, save <= once / 60 s when dirty
void flush();                // immediate save if dirty (before launching a tool)
const ocho::State &state();
int level();
ocho::Anim anim();           // current anim (LevelUp window 2.5 s, Satisfied window 3 s)
// Order: SubGhz, Nrf24, Lora, Wifi, Ble, Ir. Absent if !toolAvailable; Active: Wifi/Ble when connected.
void plugs(ocho::Plug out[6]);
void setTimeTrusted();       // called on NTP / manual clock set (not persisted)
bool timeTrusted();
std::string bubbleLine();    // French line for the current anim (cap line first after boot)

} // namespace ocho_svc

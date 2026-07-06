# QuPID — Persistent Configuration Reference

All information in this document is derived directly from
`src/main.cpp`.  Every field name, type, and default value is
traceable to the `struct_config` definition (lines 57–145) and the
`load_defaults()` function (lines 328–400).

---

## 1. Storage Backend

| Property | Value |
|---|---|
| Filesystem | **LittleFS** (configured via `board_build.filesystem = littlefs` in `platformio.ini`) |
| Mount point | `/` (LittleFS root; mounted with `LittleFS.begin()` in `setup()`, line 1341) |
| File name | **`config`** (LittleFS root path; default argument to `save_config()` / `load_config()`, lines 402 and 433) |
| Serialisation | Raw binary `memcpy` of the entire `struct_config` struct — no JSON, no key-value encoding |
| Version guard | On load, `config.ver_major` and `config.ver_minor` are compared against the compile-time constants `VER_MAJOR` (0) and `VER_MINOR` (30); a mismatch causes the file to be rejected and defaults to be used instead (lines 453–457) |

> **Note:** The file is written by removing the old file first
> (`LittleFS.remove(file_name)`) and then opening a new one for
> writing (`LittleFS.open(file_name, "w")`).  There is no atomic
> rename; a power failure during a write will leave the filesystem
> without a valid config file, causing the firmware to fall back to
> compiled-in defaults on the next boot.

---

## 2. Persisted Fields

The struct written to disk is `struct_config Conf` (`src/main.cpp`
line 159).  The table below lists every member in declaration order.

### 2.1 File-format header

These fields are used only for version validation; they are not
user-configurable.

| Field | C type | Default value | Notes |
|---|---|---|---|
| `app_id` | `char[6]` | `"QuPID"` | Magic string; checked implicitly via `ver_major`/`ver_minor` |
| `ver_major` | `uint8_t` | `0` (`VER_MAJOR`) | Changing this discards all saved settings |
| `ver_minor` | `uint8_t` | `30` (`VER_MINOR`) | Changing this discards all saved settings |
| `ver_patch` | `uint16_t` | `98` (`VER_PATCH`) | Not checked on load; informational only |

### 2.2 Startup / operating mode

| Field | C type | Default value | Web UI label | Notes |
|---|---|---|---|---|
| `Default_mode` | `uint8_t` | `0` (`MODE_BASIC`) | "Default mode" (Basic / Adaptive / Program) | Applied at boot via `set_mode(Conf.Default_mode)` (line 1379) |

### 2.3 Serial logging

| Field | C type | Default value | Web UI label | Notes |
|---|---|---|---|---|
| `Log_enabled` | `bool` | `true` | "Serial data output" | When `true`, each PID cycle prints `time`, `mode`, `sv`, `pv`, `pwm` to the serial port at 115 200 baud |

### 2.4 Display

| Field | C type | Default value | Web UI label | Notes |
|---|---|---|---|---|
| `Display_brightness` | `uint8_t` | `10` | "Display brightness" | Range 0–15; passed to `MAX7219_SetBrightness()` |
| `Display_heartbeat` | `bool` | `true` | "Display heartbeat" | When `true`, brightness pulses slowly to show the MCU is alive |

### 2.5 WiFi access-point settings

| Field | C type | Default value | Web UI label | Notes |
|---|---|---|---|---|
| `AP_hidden` | `bool` | `false` | "WiFi hidden" | Hides the SSID from scan results |
| `AP_radio_channel` | `uint8_t` | `3` | "WiFi channel" | Range 1–14; passed to `WiFi.softAP()` |
| `AP_ip_addr[4]` | `uint8_t[4]` | `{192, 168, 190, 1}` | *(not exposed in web UI)* | Access-point IP address |
| `AP_ip_mask[4]` | `uint8_t[4]` | `{255, 255, 255, 0}` | *(not exposed in web UI)* | Subnet mask |
| `AP_ip_gw[4]` | `uint8_t[4]` | `{0, 0, 0, 0}` | *(not exposed in web UI)* | DHCP gateway address |

> The WiFi **password** is *not* persisted.  It is generated at
> runtime from the ESP8266 MAC address:
> `sprintf(AP_password, "%02X%02X%02X%02X", ap_mac[5], ap_mac[0], ap_mac[2], ap_mac[0])`
> (line 1399).  The SSID is similarly derived from the MAC and the
> `app_id` string (line 1396).

### 2.6 Temperature sensor

| Field | C type | Default value | Web UI label | Notes |
|---|---|---|---|---|
| `Sensor_multiplier` | `float` | `1.0` | "Sensor multiplier" | Raw MAX6675 reading is multiplied by this value before use |

### 2.7 Setpoint limits and default

| Field | C type | Default value | Web UI label | Notes |
|---|---|---|---|---|
| `Setpoint_min` | `float` | `0.0` °C | "Setpoint_min, °C" | Lower bound enforced by encoder interrupt and web spinner |
| `Setpoint_max` | `float` | `300.0` °C | "Setpoint_max, °C" | Upper bound enforced by encoder interrupt and web spinner |
| `Setpoint_default` | `float` | `0.0` °C | "Default setpoint, °C" | Encoder position set at boot via `set_encoder_value(Conf.Setpoint_default)` (line 1378) |

### 2.8 Safety

| Field | C type | Default value | Web UI label | Notes |
|---|---|---|---|---|
| `Heater_temp_safety_limit` | `uint16_t` | `350` °C | "Safety limit, °C" | Heater is forced off whenever `Sensor_corrected >= Heater_temp_safety_limit` |

### 2.9 PID controller — timing and mode

| Field | C type | Default value | Web UI label | Notes |
|---|---|---|---|---|
| `PID_interval` | `uint16_t` | `1000` ms | "PID interval, seconds" | Stored in milliseconds; the web UI spinner shows seconds and multiplies by 1000 on write (line 1277) |
| `PID_adaptive_threshold` | `uint8_t` | `50` °C | "Gap, °C" | In adaptive mode: if `|setpoint − temperature| < threshold`, conservative gains are used; otherwise aggressive gains are used |

### 2.10 PID gains — Basic mode

| Field | C type | Default value | Web UI label |
|---|---|---|---|
| `Kp_default` | `float` | `4.0` | "Kp" (Basic mode) |
| `Ki_default` | `float` | `1.0` | "Ki" (Basic mode) |
| `Kd_default` | `float` | `2.0` | "Kd" (Basic mode) |

> These three fields are also overwritten automatically when the
> Autotuner completes (lines 738–741), and that result is immediately
> saved to flash without requiring the user to press "SAVE TO FLASH".

### 2.11 PID gains — Adaptive mode (conservative)

| Field | C type | Default value | Web UI label |
|---|---|---|---|
| `Kp_conservative` | `float` | `1.0` | "Kp" (Conservative) |
| `Ki_conservative` | `float` | `0.5` | "Ki" (Conservative) |
| `Kd_conservative` | `float` | `4.0` | "Kd" (Conservative) |

### 2.12 PID gains — Adaptive mode (aggressive)

| Field | C type | Default value | Web UI label |
|---|---|---|---|
| `Kp_aggressive` | `float` | `15.0` | "Kp" (Aggressive) |
| `Ki_aggressive` | `float` | `1.0` | "Ki" (Aggressive) |
| `Kd_aggressive` | `float` | `0.0` | "Kd" (Aggressive) |

### 2.13 Autotuner (sTune) parameters

These fields are stored in the config struct but are **not currently
exposed in the web UI** (no `GP.SPINNER` / `GP.NUMBER_F` calls for
them were found in `webui_build()`).  They can only be changed by
editing the source or by directly modifying the config file.

| Field | C type | Default value | Notes |
|---|---|---|---|
| `Stuner_samples` | `uint16_t` | `60` | Maximum number of samples for the sTune test |
| `Stuner_testTimeSec` | `uint32_t` | `60` s | Total test duration |
| `Stuner_settleTimeSec` | `uint32_t` | `1` s | Settling time before the test starts |
| `Stuner_outputStart` | `float` | `0.0` | Initial control output during settle phase |
| `Stuner_outputStep` | `float` | `12.75` (`HEATER_PWM_MAX / 20` = `255 / 20`) | Stepped output value during the test |
| `Stuner_debounce` | `uint8_t` | `1` | Debounce count |

### 2.14 Program mode

| Field | C type | Default value | Web UI label | Notes |
|---|---|---|---|---|
| `Program1[8]` | `int32_t[8]` | `{0, 0, 0, 0, 0, 0, 0, 0}` | "Delay, sec" / "Setpoint, °C" | Even indices (0, 2, 4, 6) are delays in seconds; odd indices (1, 3, 5, 7) are setpoints in °C |
| `Program1_active[8]` | `bool[8]` | `{false, …}` (all false) | Toggle switch per step | Steps with `active == false` are skipped at runtime |
| `Program1_temp_threshold` | `uint8_t` | `2` % | "Setpoint match threshold, %" | A setpoint step advances when `|target − actual| ≤ (actual / 100) × threshold` |
| `Program1_turn_off` | `bool` | `true` | "Turn off heater" | When `true`, the heater is turned off after the last program step; when `false`, the device switches to Basic mode holding the last setpoint |

---

## 3. Save / Load Trigger Points

### 3.1 On boot (`setup()`, lines 1319–1439)

1. `load_defaults()` is called unconditionally to populate `Conf` with
   compiled-in defaults (line 1338).
2. LittleFS is mounted (line 1341).
3. **Factory-reset shortcut:** if the encoder button is held down
   during power-on, `load_defaults()` + `save_config()` are called and
   the device reboots (lines 1351–1368).  The display shows `CFG RST`
   for 5 seconds.
4. `load_config()` is called (line 1372).  If the file `/config` does
   not exist, or if `ver_major` / `ver_minor` do not match the
   compiled-in values, the call returns `false` and the defaults loaded
   in step 1 remain active (no automatic save is performed in this
   case).
5. `Conf.Setpoint_default` is applied to the encoder position and
   `Conf.Default_mode` is applied as the active mode (lines 1378–1379).

### 3.2 On "SAVE TO FLASH" button press (web UI `/settings` page)

Triggered by `p.click("save_settings")` in `webui_action()` (line
1287).

1. All form fields on the Settings page have already been written into
   `Conf` by the individual `webui.clickInt()` / `webui.clickFloat()` /
   `webui.clickBool()` calls that fire on every individual field change
   (lines 1237–1285).  These changes are **in-RAM only** until the
   button is pressed.
2. `save_config()` serialises the entire `Conf` struct to
   `/config` on LittleFS (line 1289).
3. `ESP.reset()` reboots the device so the new settings take effect
   cleanly (line 1290).

### 3.3 On Autotuner completion (automatic save)

When `aTune.Runtime()` returns non-zero (autotuner finished),
`Conf.Kp_default`, `Conf.Ki_default`, and `Conf.Kd_default` are
updated with the tuned values and `save_config()` is called
immediately (lines 738–741).  **No user action is required and no
reboot is performed.**  The new gains are active in the running
session and persisted to flash.

### 3.4 Admin page — "Reboot to defaults"

Triggered by `p.click("Admin_defaults_save")` (line 1298).

1. `load_defaults()` resets `Conf` to compiled-in defaults.
2. `save_config()` writes those defaults to `/config`.
3. `ESP.reset()` reboots.

### 3.5 Admin page — "Apply defaults" (RAM only, no save)

Triggered by `p.click("Admin_defaults")` (line 1293).

`load_defaults()` resets `Conf` in RAM only.  Nothing is written to
flash.  The defaults will be lost on the next reboot unless the user
subsequently presses "SAVE TO FLASH".

---

## 4. Config File Layout (binary)

The file is a flat binary image of `struct_config` written with a
single `File::write(buffer, sizeof(struct_config))` call.  Field
offsets depend on the compiler's struct-packing rules (GCC for Xtensa
with default alignment).  The struct is not padded explicitly, so the
layout may change if fields are reordered or if the toolchain version
changes.  The version guard (`ver_major` + `ver_minor`) is the only
forward/backward compatibility mechanism.

```
Offset  Size  Field
------  ----  -----
0       6     app_id          ("QuPID\0")
6       1     ver_major
7       1     ver_minor
8       2     ver_patch
10      1     Default_mode
11      1     Log_enabled
12      1     Display_brightness
13      1     Display_heartbeat
14      1     AP_hidden
15      1     AP_radio_channel
16      4     AP_ip_addr[4]
20      4     AP_ip_mask[4]
24      4     AP_ip_gw[4]
28      4     Sensor_multiplier   (float)
32      4     Setpoint_min        (float)
36      4     Setpoint_max        (float)
40      4     Setpoint_default    (float)
44      2     Heater_temp_safety_limit
46      2     PID_interval
48      1     PID_adaptive_threshold
49      4     Kp_default          (float)
53      4     Ki_default          (float)
57      4     Kd_default          (float)
61      4     Kp_conservative     (float)
65      4     Ki_conservative     (float)
69      4     Kd_conservative     (float)
73      4     Kp_aggressive       (float)
77      4     Ki_aggressive       (float)
81      4     Kd_aggressive       (float)
85      2     Stuner_samples
87      4     Stuner_testTimeSec  (uint32_t)
91      4     Stuner_settleTimeSec(uint32_t)
95      4     Stuner_outputStart  (float)
99      4     Stuner_outputStep   (float)
103     1     Stuner_debounce
104     32    Program1[8]         (int32_t × 8)
136     1     Program1_temp_threshold
137     8     Program1_active[8]  (bool × 8)
145     1     Program1_turn_off
```

> ⚠️ Offsets above assume no implicit padding is inserted by the
> compiler between fields.  Treat them as approximate; use
> `offsetof(struct_config, field)` in the firmware if you need exact
> values.

# QuPID — Persistent Configuration Reference

This document describes how QuPID stores and restores its configuration on the
ESP8266.  Every value, type, and default listed here is taken directly from
`src/main.cpp`.

---

## 1. Storage Backend

| Property | Value |
|---|---|
| Filesystem | **LittleFS** (configured in `platformio.ini`: `board_build.filesystem = littlefs`) |
| Mount call | `LittleFS.begin()` — called in `setup()` (line 1341) |
| File path | **`config`** (LittleFS root; no leading slash in the `open()` call — lines 414, 439) |
| Serialisation | Raw binary `memcpy` of the entire `struct_config` struct into a byte buffer, then written with `File::write()` / read back with `File::readBytes()` (lines 406–420, 435–450) |
| Version guard | On load, `config.ver_major` and `config.ver_minor` are compared against the compile-time constants `VER_MAJOR` (`0`) and `VER_MINOR` (`30`). If either differs the file is rejected and firmware-defaults are used instead (lines 453–457). |

> **No EEPROM and no `Preferences` (NVS) are used.**  The only persistent
> storage is the single LittleFS file described above.

---

## 2. Persisted Fields

All fields are members of `struct_config Conf` (defined at lines 57–145 of
`src/main.cpp`).  Defaults are set by `load_defaults()` (lines 328–400).

### 2.1 File / Version Header

| Field | C type | Default | Notes |
|---|---|---|---|
| `app_id` | `char[6]` | `"QuPID"` | Magic string; used in SSID generation |
| `ver_major` | `uint8_t` | `0` (`VER_MAJOR`) | Changing this discards saved config |
| `ver_minor` | `uint8_t` | `30` (`VER_MINOR`) | Changing this discards saved config |
| `ver_patch` | `uint16_t` | `98` (`VER_PATCH`) | Not checked on load; informational only |

### 2.2 Startup / Operating Mode

| Field | C type | Default | Notes |
|---|---|---|---|
| `Default_mode` | `uint8_t` | `0` (`MODE_BASIC`) | Applied at boot via `set_mode(Conf.Default_mode)` (line 1379). `0`=Basic, `1`=Adaptive, `2`=Program |
| `Setpoint_default` | `float` | `0.0` °C | Initial encoder/setpoint position at boot (line 1378) |

### 2.3 Setpoint Limits & Sensor Correction

| Field | C type | Default | Notes |
|---|---|---|---|
| `Setpoint_min` | `float` | `0.0` °C | Lower bound for encoder and web spinner |
| `Setpoint_max` | `float` | `300.0` °C | Upper bound for encoder and web spinner |
| `Sensor_multiplier` | `float` | `1.0` | Raw MAX6675 reading is multiplied by this value before use (`Sensor_corrected = Sensor_raw * Conf.Sensor_multiplier`, line 578) |
| `Heater_temp_safety_limit` | `uint16_t` | `350` °C | Heater is forced off when `Sensor_corrected >= Heater_temp_safety_limit` (line 634) |

### 2.4 PID — Basic Mode Gains

| Field | C type | Default | Notes |
|---|---|---|---|
| `Kp_default` | `float` | `4.0` | Proportional gain for Basic and Program modes |
| `Ki_default` | `float` | `1.0` | Integral gain for Basic and Program modes |
| `Kd_default` | `float` | `2.0` | Derivative gain for Basic and Program modes |

### 2.5 PID — Adaptive Mode Gains

| Field | C type | Default | Notes |
|---|---|---|---|
| `PID_adaptive_threshold` | `uint8_t` | `50` °C | Gap between SV and PV that switches between conservative and aggressive gains |
| `Kp_conservative` | `float` | `1.0` | Proportional gain when `gap < PID_adaptive_threshold` |
| `Ki_conservative` | `float` | `0.5` | Integral gain (conservative) |
| `Kd_conservative` | `float` | `4.0` | Derivative gain (conservative) |
| `Kp_aggressive` | `float` | `15.0` | Proportional gain when `gap >= PID_adaptive_threshold` |
| `Ki_aggressive` | `float` | `1.0` | Integral gain (aggressive) |
| `Kd_aggressive` | `float` | `0.0` | Derivative gain (aggressive) |

### 2.6 PID — Timing

| Field | C type | Default | Notes |
|---|---|---|---|
| `PID_interval` | `uint16_t` | `1000` ms | Period between PID controller calls; stored in milliseconds, displayed/entered in seconds via the web UI (`PID_interval / 1000`, line 936) |

### 2.7 Autotuner (STune) Parameters

These fields configure the step-response autotuner.  They are exposed on the
Autotuner page and saved together with the rest of the config.

| Field | C type | Default | Notes |
|---|---|---|---|
| `Stuner_samples` | `uint16_t` | `60` | Number of samples for the step-response test |
| `Stuner_testTimeSec` | `uint32_t` | `60` s | Total test duration |
| `Stuner_settleTimeSec` | `uint32_t` | `1` s | Settling time before the step |
| `Stuner_outputStart` | `float` | `0` | Initial PWM output during settle phase |
| `Stuner_outputStep` | `float` | `12` (`HEATER_PWM_MAX / 20` = `255 / 20`, integer division) | Stepped PWM output during the test |
| `Stuner_debounce` | `uint8_t` | `1` | Debounce count for the tuner |

> When the autotuner finishes successfully, `Kp_default`, `Ki_default`, and
> `Kd_default` are overwritten with the computed values and `save_config()` is
> called automatically (lines 738–741).

### 2.8 Display

| Field | C type | Default | Notes |
|---|---|---|---|
| `Display_brightness` | `uint8_t` | `10` | MAX7219 brightness level (0–15) |
| `Display_heartbeat` | `bool` | `true` | Enables the pulsing brightness animation that shows the MCU is alive |

### 2.9 Serial Logging

| Field | C type | Default | Notes |
|---|---|---|---|
| `Log_enabled` | `bool` | `true` | When `true`, each PID cycle prints `time`, `mode`, `sv`, `pv`, `pwm` to the serial port at 115200 baud (line 267) |

### 2.10 WiFi Access-Point Settings

The password is **not** stored in the config struct — it is derived at runtime
from the ESP8266 MAC address (line 1399) and cannot be changed via the web UI.

| Field | C type | Default | Notes |
|---|---|---|---|
| `AP_hidden` | `bool` | `false` | Hides the SSID from scan results |
| `AP_radio_channel` | `uint8_t` | `3` | 802.11 channel (1–14) |
| `AP_ip_addr[4]` | `uint8_t[4]` | `{192, 168, 190, 1}` | Soft-AP IP address |
| `AP_ip_mask[4]` | `uint8_t[4]` | `{255, 255, 255, 0}` | Subnet mask |
| `AP_ip_gw[4]` | `uint8_t[4]` | `{0, 0, 0, 0}` | DHCP gateway (disabled by default) |

### 2.11 Program Mode

Program 1 consists of up to 8 alternating steps: even-indexed steps are
**delays** (seconds), odd-indexed steps are **setpoints** (°C).

| Field | C type | Default | Notes |
|---|---|---|---|
| `Program1[8]` | `int32_t[8]` | all `0` | Step values: `[0]`=delay s, `[1]`=setpoint °C, `[2]`=delay s, … |
| `Program1_active[8]` | `bool[8]` | all `false` | Enables each step; inactive steps are skipped |
| `Program1_temp_threshold` | `uint8_t` | `2` % | Setpoint-match tolerance: step advances when `|SV − PV| ≤ (PV / 100) × threshold` |
| `Program1_turn_off` | `bool` | `true` | If `true`, heater is turned off when all steps complete; if `false`, device switches to Basic mode at the last setpoint |

---

## 3. Save / Load Trigger Points

### 3.1 On Boot (`setup()`, lines 1319–1438)

1. `load_defaults()` is always called first to populate `Conf` with firmware
   defaults (line 1338).
2. `LittleFS.begin()` mounts the filesystem (line 1341).
3. **Factory-reset shortcut**: if the encoder button is held low at power-on,
   `load_defaults()` is called again, `save_config()` writes the defaults to
   flash, and the device reboots (lines 1351–1368).  The display shows
   `CFG RST` for 5 seconds.
4. `load_config()` attempts to read `config` from LittleFS (line 1372).
   - If the file is missing or the version header does not match, the call
     returns `false` and the firmware-defaults loaded in step 1 remain active.
   - If the file is valid, `Conf` is overwritten with the stored values.
5. `set_encoder_value(Conf.Setpoint_default)` and `set_mode(Conf.Default_mode)`
   apply the loaded startup parameters (lines 1378–1379).

### 3.2 On WiFi "SAVE TO FLASH" Button

Clicking **SAVE TO FLASH** on the `/settings` page triggers:

```
save_config();   // writes Conf to LittleFS "config"
ESP.reset();     // reboots so new settings take effect
```

(lines 1287–1291)

All fields shown in the Settings tabs (Prefs, PID, Misc, Program) are updated
in `Conf` in real time as the user interacts with the web controls
(`webui_action()`, lines 1237–1285), but they are **not** persisted until
**SAVE TO FLASH** is clicked.

### 3.3 On Autotuner Completion

When the step-response autotuner finishes, `Kp_default`, `Ki_default`, and
`Kd_default` are updated and `save_config()` is called **automatically**
without any user action (lines 738–741):

```cpp
Conf.Kp_default = aTune.GetKp();
Conf.Ki_default = aTune.GetKi();
Conf.Kd_default = aTune.GetKd();
save_config();
```

### 3.4 Admin Page Actions

| Button | Effect |
|---|---|
| **Apply defaults** | Calls `load_defaults()` in RAM only; not saved to flash until **SAVE TO FLASH** is also clicked |
| **Reboot to defaults** | Calls `load_defaults()` + `save_config()` + `ESP.reset()` — overwrites flash with defaults and reboots |
| **Reboot** | `ESP.reset()` only; no config change |

(lines 1293–1308)

---

## 4. Config Invalidation

If `VER_MAJOR` or `VER_MINOR` is changed in the source and the firmware is
reflashed, the version check in `load_config()` will fail and the stored
`config` file will be silently ignored.  The device will boot with firmware
defaults.  The old file remains on LittleFS until a new save overwrites it.

The `VER_PATCH` field is stored but **not** checked on load, so patch-level
reflashes preserve the existing configuration.

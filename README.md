# FingerPrint Module (fpm)

A sensor-agnostic C11 static library for fingerprint enrollment, identification, and management. The concrete sensor driver is selected at **compile time** via a CMake option.

The project comes with an interactive CLI test application.

## Features

- Enroll fingerprints with a two-scan capture flow
- Identify a placed finger against all stored fingerprints
- Optional per-fingerprint metadata (function code, finger ID, UUID)
- List all stored fingerprints with their metadata
- Delete by ID, by UUID, or all at once
- Semantic LED feedback states (driver maps these to its hardware visuals)
- UART transport injected via function pointers — works on any platform
- Sensor-specific configuration passed as an opaque pointer at init time

## Supported Sensors

| Sensor | Driver | Notes |
|--------|--------|-------|
| GROW R503 | `r503` (default) | UART, 3.3 V, internal library up to 200 fingerprints, aura-ring LED |

## Test Application

`test/main.c` is an interactive CLI that exercises all library functions against a real sensor connected over a serial port:

```sh
./build/test/fpm_test /dev/ttyUSB0
```

The menu covers: communication test, enroll with and without metadata, scan with and without metadata, list, edit metadata, delete by ID / by UUID / all, and LED test.

Test App Preview:
```sh
  ╔══════════════════════════════════════╗
  ║     FingerPrint Module Test App      ║
  ╚══════════════════════════════════════╝
  /dev/ttyUSB0

   [1]  Test sensor communication
   [2]  Add fingerprint
   [3]  Add fingerprint with metadata
   [4]  Scan fingerprint
   [5]  Scan fingerprint + metadata
   [6]  List all fingerprints
   [7]  Edit fingerprint metadata
   [8]  Delete fingerprint by ID
   [9]  Delete all fingerprints
  [10]  Delete by UUID
  [11]  LED notification test
   [0]  Exit
  > 
```

## Repository Layout

```
fpm/
├── src/
│   ├── fpm.h                     # Public API
│   ├── fpm.c                     # API implementation
│   ├── sensor_driver.h           # HAL interface (internal)
│   ├── sensor_driver_r503.c      # R503 HAL implementation
│   └── sensor_driver_r503_cfg.h  # R503 sensor-specific config struct
├── sub/
│   └── r503/                     # R503 low-level driver (submodule)
├── test/
│   └── main.c                    # Interactive CLI test application
└── CMakeLists.txt
```

## Building

### Prerequisites

- CMake ≥ 3.14
- A C11 compiler

### Clone with submodules

```sh
git clone --recurse-submodules https://github.com/TomOdw/FingerPrintModule.git
```

### Build the library and test application

```sh
mkdir build && cd build
cmake ..
cmake --build .
```

To select a sensor driver explicitly (currently only `r503` is available):

```sh
cmake .. -DFPM_SENSOR=r503
```

### Consuming as a CMake subdirectory

```cmake
add_subdirectory(fpm)
target_link_libraries(your_target PRIVATE fpm)
```

The `fpm` target exposes `src/` as a public include directory, so `#include "fpm.h"` works immediately.

## Integration

### 1 — Provide UART callbacks

The library does not access UART hardware directly. Implement two functions matching the callback types and pass them at init time:

```c
// Write i_buf_size bytes to the sensor UART
fpm_RC_t my_uart_write(const uint8_t *i_buf, uint32_t i_buf_size)
{
    // platform write ...
    return FPM_RC_OK;
}

// Read i_buf_size bytes from the sensor UART; store actual count in *o_bytes_read
fpm_RC_t my_uart_read(uint8_t *o_buf, uint32_t i_buf_size, uint32_t *o_bytes_read)
{
    // platform read with timeout ...
    return FPM_RC_OK;  // or FPM_RC_ERR_COMMUNICATION on failure
}
```

### 2 — Initialize the library

```c
#include "fpm.h"
#include "sensor_driver_r503_cfg.h"   // only needed for non-default R503 config

// Optional: override R503 address/password (omit sensor_cfg or set NULL for defaults)
static const fpm_r503_cfg_t r503_cfg = {
    .module_address  = FPM_R503_DEFAULT_ADDRESS,
    .module_password = FPM_R503_DEFAULT_PASSWORD,
};

static const fpm_cfg_t cfg = {
    .uart_write_bytes = my_uart_write,
    .uart_read_bytes  = my_uart_read,
    .logging_func     = NULL,          // optional
    .sensor_cfg       = &r503_cfg,     // NULL uses factory defaults
};

fpm_RC_t rc = fpm_init(&cfg);
```

### 3 — Enroll a fingerprint

```c
uint16_t id = 0;

fpm_enroll_scan(1);   // capture first image
fpm_enroll_scan(2);   // capture second image
fpm_RC_t rc = fpm_enroll_commit(&id);

if (rc == FPM_RC_OK)
{
    // optionally attach metadata
    fpm_fingerprint_meta_t meta = { .function_code = 1, .finger_id = 0, .uuid = 42 };
    fpm_write_fingerprint_meta(id, &meta);
}
```

### 4 — Identify a finger

```c
uint16_t id = 0, score = 0;
fpm_RC_t rc = fpm_scan_fingerprint(&id, &score);

if (rc == FPM_RC_OK)
{
    fpm_fingerprint_meta_t meta = {0};
    fpm_read_fingerprint_meta(id, &meta);
    // use id, score, meta ...
}
else if (rc == FPM_RC_NO_MATCH)
{
    // no fingerprint matched
}
```

## API Reference

### Lifecycle

| Function | Description |
|----------|-------------|
| `fpm_init(cfg)` | Initialize the library and sensor driver |
| `fpm_test_communication()` | Verify the sensor is reachable |

### Enrollment

| Function | Description |
|----------|-------------|
| `fpm_enroll_scan(scan_num)` | Capture one image (call with 1, then 2) |
| `fpm_enroll_commit(&id)` | Process both scans and store the result |

### Identification

| Function | Description |
|----------|-------------|
| `fpm_scan_fingerprint(&id, &score)` | Match a placed finger against all stored fingerprints |

### Metadata

| Function | Description |
|----------|-------------|
| `fpm_write_fingerprint_meta(id, &meta)` | Write or update metadata for a stored fingerprint |
| `fpm_read_fingerprint_meta(id, &meta)` | Read metadata for a stored fingerprint |

Metadata is optional and composable — enroll first, then attach metadata in a separate call. Writing to the same ID again overwrites the previous entry. Fingerprints enrolled without metadata appear in the list with all meta fields set to zero.

```c
typedef struct {
    uint8_t function_code; // application-defined code  (5 bits, 0–31)
    uint8_t finger_id;     // which finger of which hand (4 bits, 0–15)
    uint8_t uuid;          // user / entity identifier   (7 bits, 0–127)
} fpm_fingerprint_meta_t;
```

### Management

| Function | Description |
|----------|-------------|
| `fpm_list_fingerprints(entries, max, &count)` | List all stored fingerprints with their metadata |
| `fpm_delete_fingerprint(id)` | Delete one fingerprint by storage slot index |
| `fpm_delete_all_fingerprints()` | Erase all stored fingerprints and metadata |
| `fpm_delete_by_uuid(uuid)` | Delete all fingerprints matching a given UUID |

### LED Feedback

```c
fpm_set_led(FPM_LED_AWAITING_FINGER);  // breathing blue on R503
fpm_set_led(FPM_LED_SCANNING);         // rapid flash during capture
fpm_set_led(FPM_LED_SCAN_SUCCESS);     // solid blue until app turns off
fpm_set_led(FPM_LED_OFF);
```

The `fpm_led_state_t` enum describes semantic states. The active sensor driver maps each state to its own hardware visual (colour, effect, speed, cycle count). Application code is independent of what the LED actually looks like.

### Return Codes

| Code | Meaning |
|------|---------|
| `FPM_RC_OK` | Success |
| `FPM_RC_NO_MATCH` | No fingerprint matched |
| `FPM_RC_NO_FINGER` | No finger detected on sensor |
| `FPM_RC_ERR_COMMUNICATION` | UART / transport failure |
| `FPM_RC_ERR_SENSOR` | Sensor reported a processing error (e.g. could not combine scans) |
| `FPM_RC_INVALID_ARG` | Bad argument passed to an fpm function |
| `FPM_RC_INVALID_CFG` | Configuration struct is incomplete or invalid |
| `FPM_RC_NOT_INITIALIZED` | `fpm_init()` has not been called |
| `FPM_RC_ERROR` | Unspecified error |

## Adding a New Sensor Driver

1. Implement every function declared in `src/sensor_driver.h`.
2. Add the new driver source and any submodule under `sub/`.
3. Extend the `FPM_SENSOR` block in `CMakeLists.txt`:
   ```cmake
   elseif(FPM_SENSOR STREQUAL "mydriver")
     add_subdirectory(sub/mydriver)
     set(FPM_SENSOR_SRC src/sensor_driver_mydriver.c)
     set(FPM_SENSOR_LIB mydriver)
   ```
4. Optionally add a `sensor_driver_mydriver_cfg.h` that exposes sensor-specific config fields the application can pass via `fpm_cfg_t.sensor_cfg`.

Application code and `fpm.h` require no changes.

## License

MIT — see source file headers.

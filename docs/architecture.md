# Firmware Register Monitor - Architecture

## System Overview

```
┌──────────────────────────────────────────────────────────┐
│  Verification Framework (Python)                         │
├──────────────────────────────────────────────────────────┤
│                                                          │
│  pytest test suite                                      │
│  ├─ Test discovery & execution                          │
│  ├─ Subprocess management                               │
│  ├─ JSON parsing & validation                           │
│  └─ Assertion & reporting                               │
│                                                          │
└────────────────┬──────────────────────────────────────────┘
                 │
                 │ subprocess.run()
                 │
┌────────────────▼──────────────────────────────────────────┐
│  CLI Interface (main.c)                                  │
├──────────────────────────────────────────────────────────┤
│                                                          │
│  Command parser & dispatcher                            │
│  ├─ init       - Initialize device                      │
│  ├─ read       - Read register                          │
│  ├─ write      - Write register                         │
│  ├─ activate   - Activate device                        │
│  ├─ validate   - Validate state                         │
│  └─ state      - Get JSON state                         │
│                                                          │
└────────────────┬──────────────────────────────────────────┘
                 │
                 │ calls
                 │
┌────────────────▼──────────────────────────────────────────┐
│  Device Core (device.c)                                  │
├──────────────────────────────────────────────────────────┤
│                                                          │
│  Device structure & operations                          │
│  ├─ Register array (16x uint32_t)                       │
│  ├─ State machine logic                                 │
│  ├─ Validation rules                                    │
│  ├─ Error handling                                      │
│  └─ JSON serialization                                  │
│                                                          │
└──────────────────────────────────────────────────────────┘
```

## Data Flow

### Write Operation

```
Python Test
    │
    └─ subprocess.run(['device_cli', 'write', '2', '42'])
        │
        └─ main.c: parse_args()
            │
            └─ device_write_register(dev, 2, 42)
                │
                ├─ Validate register ID
                ├─ Check for read-only
                ├─ Apply state machine logic
                └─ Update device->registers[2]
                    │
                    └─ return success/failure
                        │
                        └─ Print JSON state
                            │
                            └─ stdout → captured by Python
                                │
                                └─ parse_json_from_output()
                                    │
                                    └─ assert in test
```

### Read Operation

```
Python Test
    │
    └─ subprocess.run(['device_cli', 'read', '4'])
        │
        └─ main.c: device_read_register()
            │
            └─ Return device->registers[4]
                │
                └─ Print "REG[4] = 0xXXXXXXXX"
                    │
                    └─ stdout → captured by Python
                        │
                        └─ Assert in test
```

## Device State Machine Implementation

### States

```c
typedef enum {
    STATUS_OFF = 0,            // Initial state
    STATUS_INITIALIZING = 1,   // Transitioning to ready
    STATUS_READY = 2,          // Ready to activate
    STATUS_ACTIVE = 3,         // Running/operational
    STATUS_ERROR = 4           // Error state
} DeviceStatus;
```

### State Transitions

```
device_write_register(dev, REG_CONTROL, value) {
    if (value == 1 && status == OFF) {
        status = INITIALIZING
        is_initialized = 1
    }
    else if (value == 2 && is_initialized) {
        status = READY
    }
    else if (value == 3 && status == READY) {
        status = ACTIVE
    }
    else {
        // Invalid transition
        return ERROR
    }
}
```

## Register Layout

```
Memory Map (16 registers, 4 bytes each):

┌─────────────────────────┐
│ REG[0] - CONTROL        │  0x00  Command/control register
├─────────────────────────┤
│ REG[1] - STATUS         │  0x04  Status/state register
├─────────────────────────┤
│ REG[2] - DATA_LOW       │  0x08  Data storage (low 32-bit)
├─────────────────────────┤
│ REG[3] - DATA_HIGH      │  0x0C  Data storage (high 32-bit)
├─────────────────────────┤
│ REG[4] - VERSION        │  0x10  Version (read-only)
├─────────────────────────┤
│ REG[5-15] - RESERVED    │  0x14-0x3C  Available for future use
└─────────────────────────┘
```

## Validation Rules

The device validates several invariants:

```c
uint8_t device_validate_state(Device* dev) {
    // Rule 1: Uninitialized device must be OFF
    if (!is_initialized && status != OFF)
        return ERROR;
    
    // Rule 2: Initialized device cannot be OFF
    if (is_initialized && status == OFF)
        return ERROR;
    
    // Rule 3: VERSION register must always be 0x00010001
    if (registers[VERSION] != 0x00010001)
        return ERROR;
    
    return SUCCESS;
}
```

## Error Handling

### Invalid Register Access

```
device_read_register(dev, 99)
    │
    └─ if (reg_id >= NUM_REGISTERS) {
        printf("ERROR: Invalid register ID: 99")
        return 0xFFFFFFFF  // Error sentinel value
    }
```

### Read-Only Register Protection

```
device_write_register(dev, REG_VERSION, 0x12345678)
    │
    └─ if (reg_id == REG_VERSION) {
        printf("ERROR: Cannot write to read-only register")
        return 0  // Failure
    }
```

### Invalid State Transitions

```
device_activate(dev)  // device currently OFF
    │
    └─ if (status != READY) {
        printf("ERROR: Device must be in READY state")
        return 0
    }
```

## Testing Strategy

### Unit Tests (via subprocess)

Each test case runs a single command and validates:

1. **Exit code:** 0 = success, non-zero = failure
2. **stdout:** Contains expected output (values, JSON, status)
3. **stderr:** Contains error messages for failure cases

### Integration Tests

Multiple commands chained together:
- Write → Read → Validate consistency
- Initialize → Transition states → Verify final state

### Boundary Tests

- Min value (0)
- Max value (0xFFFFFFFF)
- Invalid values (out of range)

## Performance Characteristics

```
Operation          Time         Notes
──────────────────────────────────────────
Subprocess spawn   ~2-5ms       Varies by system
Register read      <1ms         O(1) lookup
Register write     <1ms         O(1) with validation
State validation   <1ms         O(1) consistency checks
JSON serialization ~0.1ms       Fixed-size output
```

**Note:** Subprocess overhead dominates; device operations are negligible.

## Memory Layout

```
Device structure:
┌────────────────────┐
│ registers[16]      │  64 bytes (16 * uint32_t)
├────────────────────┤
│ is_initialized     │  1 byte (uint8_t)
├────────────────────┤
│ current_status     │  1 byte (uint8_t)
├────────────────────┤
│ [padding]          │  6 bytes (alignment)
└────────────────────┘
Total: ~72 bytes per device instance
```

## Communication Protocol

### JSON State Format

```json
{
  "initialized": 1,
  "status": 3,
  "reg_control": 3,
  "reg_status": 0,
  "reg_data_low": 42,
  "reg_data_high": 0,
  "reg_version": 65537
}
```

### Error Response Format

```
stderr: ERROR: [error message]
exit code: non-zero (1)
```

### Success Response Format

```
stdout: SUCCESS: [operation description]
        [optional: JSON state]
exit code: 0
```

## Extensibility Points

1. **Add new registers:** Define in device.h, implement in device.c
2. **Add new operations:** Extend main.c CLI
3. **Add new validation rules:** Update device_validate_state()
4. **Add new test cases:** Extend test_firmware.py

## Design Rationale

### Why C for Firmware?

- Direct control over memory and registers
- Similar to real embedded systems code
- Minimal dependencies
- Clear, predictable behavior

### Why Python for Testing?

- Easy to write and maintain tests
- Rich assertion & reporting capabilities
- Standard in industry (pytest)
- Good subprocess integration

### Why JSON for State?

- Human-readable debugging
- Easy for tools to parse
- Language-agnostic
- Mirrors real firmware debug interfaces

---

**This architecture demonstrates the separation of concerns between firmware implementation and verification testing, a key principle in professional firmware engineering.**

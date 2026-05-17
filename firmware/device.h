#ifndef DEVICE_H
#define DEVICE_H

#include <stdint.h>
#include <stdio.h>

/**
 * Device Register Definitions
 * Simulates a simple hardware device with 16 registers
 */

#define NUM_REGISTERS 16
#define DEVICE_MAX_VALUE 0xFFFFFFFF

/* Register IDs */
#define REG_CONTROL     0
#define REG_STATUS      1
#define REG_DATA_LOW    2
#define REG_DATA_HIGH   3
#define REG_VERSION     4

/* Status values */
typedef enum {
    STATUS_OFF = 0,
    STATUS_INITIALIZING = 1,
    STATUS_READY = 2,
    STATUS_ACTIVE = 3,
    STATUS_ERROR = 4
} DeviceStatus;

/* Device structure */
typedef struct {
    uint32_t registers[NUM_REGISTERS];
    uint8_t is_initialized;
    DeviceStatus current_status;
} Device;

/**
 * Device Operations
 */

/* Initialize a new device */
Device* device_init(void);

/* Cleanup device */
void device_cleanup(Device* dev);

/* Read from a register */
uint32_t device_read_register(Device* dev, uint8_t reg_id);

/* Write to a register */
uint8_t device_write_register(Device* dev, uint8_t reg_id, uint32_t value);

/* Get current device status */
DeviceStatus device_get_status(Device* dev);

/* Set device to active state (requires initialization) */
uint8_t device_activate(Device* dev);

/* Validate device state */
uint8_t device_validate_state(Device* dev);

/* Get device state as JSON string (for testing) */
char* device_get_state_json(Device* dev);

#endif // DEVICE_H

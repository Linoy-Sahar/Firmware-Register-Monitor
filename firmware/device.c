#include "device.h"
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#define _POSIX_C_SOURCE 200809L

/**
 * device_init - Initialize a new device
 * Sets all registers to 0, status to OFF
 */
Device* device_init(void) {
    Device* dev = (Device*)malloc(sizeof(Device));
    if (!dev) {
        fprintf(stderr, "ERROR: Failed to allocate memory for device\n");
        return NULL;
    }

    memset(dev->registers, 0, sizeof(dev->registers));
    dev->is_initialized = 0;
    dev->current_status = STATUS_OFF;

    /* Set version register (read-only conceptually) */
    dev->registers[REG_VERSION] = 0x00010001;

    return dev;
}

/**
 * device_cleanup - Free device memory
 */
void device_cleanup(Device* dev) {
    if (dev) {
        free(dev);
    }
}

/**
 * device_read_register - Read from a register
 * Returns the register value, or 0xFFFFFFFF on error
 */
uint32_t device_read_register(Device* dev, uint8_t reg_id) {
    if (!dev) {
        fprintf(stderr, "ERROR: Device is NULL\n");
        return 0xFFFFFFFF;
    }

    /* Allow read from registers 0-15 (NUM_REGISTERS = 16) */
    if (reg_id >= NUM_REGISTERS) {
        fprintf(stderr, "ERROR: Invalid register ID: %d (must be 0-%d)\n", reg_id, NUM_REGISTERS - 1);
        return 0xFFFFFFFF;
    }

    return dev->registers[reg_id];
}

/**
 * device_write_register - Write to a register
 * Returns 1 on success, 0 on failure
 */
uint8_t device_write_register(Device* dev, uint8_t reg_id, uint32_t value) {
    if (!dev) {
        fprintf(stderr, "ERROR: Device is NULL\n");
        return 0;
    }

    if (reg_id >= NUM_REGISTERS) {
        fprintf(stderr, "ERROR: Invalid register ID: %d\n", reg_id);
        return 0;
    }

    /* Version register is read-only */
    if (reg_id == REG_VERSION) {
        fprintf(stderr, "ERROR: Cannot write to read-only register (VERSION)\n");
        return 0;
    }

    /* Control register can only be written with valid values */
    if (reg_id == REG_CONTROL) {
        if (value > 3) {
            fprintf(stderr, "ERROR: Invalid CONTROL value: %d\n", value);
            return 0;
        }
        
        /* State machine logic */
        if (value == 1 && dev->current_status == STATUS_OFF) {
            /* Transition from OFF to INITIALIZING */
            dev->current_status = STATUS_INITIALIZING;
            dev->is_initialized = 1;
        } else if (value == 2 && dev->is_initialized) {
            /* Transition to READY */
            dev->current_status = STATUS_READY;
        } else if (value == 3 && dev->current_status == STATUS_READY) {
            /* Transition to ACTIVE */
            dev->current_status = STATUS_ACTIVE;
        }
    }

    dev->registers[reg_id] = value;
    return 1;
}

/**
 * device_get_status - Get current device status
 */
DeviceStatus device_get_status(Device* dev) {
    if (!dev) {
        return STATUS_ERROR;
    }
    return dev->current_status;
}

/**
 * device_activate - Transition device to ACTIVE state
 * Device must be initialized and in READY state
 */
uint8_t device_activate(Device* dev) {
    if (!dev) {
        fprintf(stderr, "ERROR: Device is NULL\n");
        return 0;
    }

    if (dev->current_status != STATUS_READY) {
        fprintf(stderr, "ERROR: Device must be in READY state to activate (current: %d)\n", 
                dev->current_status);
        return 0;
    }

    dev->current_status = STATUS_ACTIVE;
    return 1;
}

/**
 * device_validate_state - Validate device consistency
 * Returns 1 if valid, 0 otherwise
 */
uint8_t device_validate_state(Device* dev) {
    if (!dev) {
        fprintf(stderr, "ERROR: Device is NULL\n");
        return 0;
    }

    /* If not initialized, status should be OFF */
    if (!dev->is_initialized && dev->current_status != STATUS_OFF) {
        fprintf(stderr, "ERROR: Uninitialized device cannot have status != OFF\n");
        return 0;
    }

    /* If initialized, status should not be OFF */
    if (dev->is_initialized && dev->current_status == STATUS_OFF) {
        fprintf(stderr, "ERROR: Initialized device cannot have status OFF\n");
        return 0;
    }

    /* Version register should always be correct */
    if (dev->registers[REG_VERSION] != 0x00010001) {
        fprintf(stderr, "ERROR: Version register corrupted\n");
        return 0;
    }

    return 1;
}

/**
 * device_get_state_json - Return device state as JSON string
 * Caller must free the returned string
 */
char* device_get_state_json(Device* dev) {
    if (!dev) {
        return strdup("{\"error\": \"Device is NULL\"}");
    }

    char buffer[1024];
    snprintf(buffer, sizeof(buffer),
        "{"
        "\"initialized\": %d, "
        "\"status\": %d, "
        "\"reg_control\": %u, "
        "\"reg_status\": %u, "
        "\"reg_data_low\": %u, "
        "\"reg_data_high\": %u, "
        "\"reg_version\": %u"
        "}",
        dev->is_initialized,
        dev->current_status,
        dev->registers[REG_CONTROL],
        dev->registers[REG_STATUS],
        dev->registers[REG_DATA_LOW],
        dev->registers[REG_DATA_HIGH],
        dev->registers[REG_VERSION]
    );

    return strdup(buffer);
}

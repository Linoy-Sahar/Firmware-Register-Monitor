#include "device.h"
#include <string.h>
#include <stdlib.h>

/**
 * Simple CLI for device testing
 * Usage:
 *   ./device_cli init
 *   ./device_cli read <reg_id>
 *   ./device_cli write <reg_id> <value>
 *   ./device_cli activate
 *   ./device_cli validate
 *   ./device_cli state
 */

int main(int argc, char* argv[]) {
    if (argc < 2) {
        fprintf(stderr, "Usage: %s <command> [args]\n", argv[0]);
        fprintf(stderr, "Commands: init, read, write, activate, validate, state\n");
        return 1;
    }

    const char* cmd = argv[1];

    /* Global device pointer for this session */
    /* In real testing, this would be persistent */
    static Device* dev = NULL;

    if (strcmp(cmd, "init") == 0) {
        dev = device_init();
        if (!dev) {
            fprintf(stderr, "ERROR: Failed to initialize device\n");
            return 1;
        }
        printf("SUCCESS: Device initialized\n");
        char* json = device_get_state_json(dev);
        printf("%s\n", json);
        free(json);
        device_cleanup(dev);
        return 0;
    }

    /* For other commands, create a new device in-memory */
    dev = device_init();
    if (!dev) {
        fprintf(stderr, "ERROR: Failed to initialize device\n");
        return 1;
    }

    if (strcmp(cmd, "read") == 0) {
        if (argc < 3) {
            fprintf(stderr, "Usage: %s read <reg_id>\n", argv[0]);
            device_cleanup(dev);
            return 1;
        }
        int reg_id = atoi(argv[2]);
        
        /* Check for invalid register before reading */
        if (reg_id < 0 || reg_id >= 16) {
            fprintf(stderr, "ERROR: Invalid register ID: %d (must be 0-15)\n", reg_id);
            device_cleanup(dev);
            return 1;
        }
        
        uint32_t value = device_read_register(dev, reg_id);
        printf("REG[%d] = 0x%08X (%u)\n", reg_id, value, value);
    }
    else if (strcmp(cmd, "write") == 0) {
        if (argc < 4) {
            fprintf(stderr, "Usage: %s write <reg_id> <value>\n", argv[0]);
            device_cleanup(dev);
            return 1;
        }
        int reg_id = atoi(argv[2]);
        uint32_t value = atoi(argv[3]);
        if (device_write_register(dev, reg_id, value)) {
            printf("SUCCESS: Wrote 0x%08X to REG[%d]\n", value, reg_id);
            char* json = device_get_state_json(dev);
            printf("%s\n", json);
            free(json);
        } else {
            printf("FAILED: Could not write to REG[%d]\n", reg_id);
            device_cleanup(dev);
            return 1;
        }
    }
    else if (strcmp(cmd, "activate") == 0) {
        /* Need to set up device state first */
        device_write_register(dev, REG_CONTROL, 1);  /* Initialize */
        device_write_register(dev, REG_CONTROL, 2);  /* Ready */
        
        if (device_activate(dev)) {
            printf("SUCCESS: Device activated\n");
            char* json = device_get_state_json(dev);
            printf("%s\n", json);
            free(json);
        } else {
            printf("FAILED: Could not activate device\n");
            device_cleanup(dev);
            return 1;
        }
    }
    else if (strcmp(cmd, "validate") == 0) {
        if (device_validate_state(dev)) {
            printf("SUCCESS: Device state is valid\n");
        } else {
            printf("FAILED: Device state is invalid\n");
            device_cleanup(dev);
            return 1;
        }
    }
    else if (strcmp(cmd, "state") == 0) {
        char* json = device_get_state_json(dev);
        printf("%s\n", json);
        free(json);
    }
    else {
        fprintf(stderr, "ERROR: Unknown command '%s'\n", cmd);
        device_cleanup(dev);
        return 1;
    }

    device_cleanup(dev);
    return 0;
}

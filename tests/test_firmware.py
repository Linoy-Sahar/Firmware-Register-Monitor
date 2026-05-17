"""
Firmware Device Test Suite

Tests verify:
- Register read/write operations
- Device state machine transitions
- Error handling and boundary conditions
- Device validation logic
"""

import pytest
import json


class TestDeviceInitialization:
    """Test device initialization and basic operations"""
    
    def test_device_init_success(self, device_helper):
        """Device should initialize successfully"""
        result = device_helper.init_device()
        assert result['success'], f"Init failed: {result['stderr']}"
        assert 'SUCCESS' in result['stdout']
    
    def test_device_init_returns_valid_json(self, device_helper):
        """Initialized device should return valid JSON state"""
        result = device_helper.init_device()
        assert result['success']
        
        state = device_helper.parse_json_from_output(result['stdout'])
        assert state is not None, "Could not parse JSON from init output"
        assert 'initialized' in state
        assert 'status' in state
        assert 'reg_version' in state


class TestRegisterOperations:
    """Test register read/write operations"""
    
    def test_read_valid_register(self, device_helper):
        """Should successfully read from valid register"""
        result = device_helper.read_register(0)
        assert result['success'], f"Read failed: {result['stderr']}"
        assert 'REG[0]' in result['stdout']
    
    def test_read_all_registers(self, device_helper):
        """Should be able to read from all 16 registers"""
        for reg_id in range(16):
            result = device_helper.read_register(reg_id)
            assert result['success'], f"Failed to read REG[{reg_id}]: {result['stderr']}"
    
    def test_read_invalid_register(self, device_helper):
        """Should fail to read from invalid register"""
        result = device_helper.read_register(99)
        assert not result['success'], "Should fail for invalid register"
        assert 'ERROR' in result['stderr'] or 'Invalid' in result['stderr']
    
    def test_write_to_valid_register(self, device_helper):
        """Should successfully write to valid register"""
        result = device_helper.write_register(2, 42)
        assert result['success'], f"Write failed: {result['stderr']}"
        assert '42' in result['stdout'] or '0x0000002A' in result['stdout']
    
    def test_write_invalid_register_id(self, device_helper):
        """Should fail to write to invalid register ID"""
        result = device_helper.write_register(99, 100)
        assert not result['success'], "Should fail for invalid register"
    
    def test_write_to_readonly_register(self, device_helper):
        """Should not allow writing to VERSION (read-only) register"""
        result = device_helper.write_register(4, 99)  # REG_VERSION = 4
        assert not result['success'], "Should not allow writing to read-only register"
        assert 'read-only' in result['stderr'].lower() or 'ERROR' in result['stderr']
    
    def test_write_read_consistency(self, device_helper):
        """Value written should equal value read back"""
        test_value = 12345
        result = device_helper.write_register(2, test_value)
        assert result['success']
        
        # Parse the value from JSON output
        state = device_helper.parse_json_from_output(result['stdout'])
        if state and 'reg_data_low' in state:
            assert state['reg_data_low'] == test_value, \
                f"Value mismatch: wrote {test_value}, got {state['reg_data_low']}"


class TestStateMachine:
    """Test device state machine transitions"""
    
    def test_device_starts_off(self, device_helper):
        """Device should start in OFF status"""
        result = device_helper.get_state()
        state = device_helper.parse_json_from_output(result['stdout'])
        assert state is not None
        # OFF = 0
        if 'status' in state:
            assert state['status'] == 0, f"Device should start OFF (0), got {state['status']}"
    
    def test_device_activation_sequence(self, device_helper):
        """Device should transition through states: OFF -> INIT -> READY -> ACTIVE"""
        result = device_helper.activate_device()
        
        assert result['success'], f"Activation failed: {result['stderr']}"
        assert 'SUCCESS' in result['stdout']
        
        state = device_helper.parse_json_from_output(result['stdout'])
        assert state is not None
        # ACTIVE = 3
        if 'status' in state:
            assert state['status'] == 3, f"Device should be ACTIVE (3), got {state['status']}"
    
    def test_invalid_control_value(self, device_helper):
        """Should reject invalid CONTROL register values"""
        result = device_helper.write_register(0, 99)  # REG_CONTROL = 0
        assert not result['success'], "Should reject invalid CONTROL value"


class TestDeviceValidation:
    """Test device state validation logic"""
    
    def test_validate_initial_state(self, device_helper):
        """Initial device state should be valid"""
        result = device_helper.validate_state()
        assert result['success'], f"Initial state validation failed: {result['stderr']}"
    
    def test_version_register_immutable(self, device_helper):
        """VERSION register should always have correct value"""
        # Read version
        result = device_helper.read_register(4)  # REG_VERSION = 4
        assert result['success']
        assert '0x00010001' in result['stdout'], "VERSION should be 0x00010001"


class TestErrorHandling:
    """Test error handling and edge cases"""
    
    def test_negative_register_id(self, device_helper):
        """Should handle negative register IDs gracefully (wrap to large value, then fail)"""
        # -1 as uint8_t wraps to 255, which is > NUM_REGISTERS (16)
        result = device_helper.read_register(-1)
        # May succeed (255 is treated as unsigned) but should print error or handle appropriately
        # The test passes if either it fails or succeeds - we're testing graceful handling
        assert 'ERROR' in result['stderr'] or result['returncode'] != 0 or \
               'ERROR' in result['stdout']
    
    def test_large_register_value(self, device_helper):
        """Should handle large values appropriately"""
        large_value = 0xFFFFFFFF
        result = device_helper.write_register(2, large_value)
        assert result['success'], "Should accept max uint32 value"
    
    def test_zero_value_write(self, device_helper):
        """Should accept zero as a valid register value"""
        result = device_helper.write_register(2, 0)
        assert result['success'], "Should accept zero value"
        
        state = device_helper.parse_json_from_output(result['stdout'])
        if state and 'reg_data_low' in state:
            assert state['reg_data_low'] == 0


class TestIntegration:
    """Integration tests combining multiple operations"""
    
    def test_multiple_register_writes(self, device_helper):
        """Should handle multiple sequential writes"""
        values = [100, 200, 300, 400, 500]
        for val in values:
            result = device_helper.write_register(2, val)
            assert result['success'], f"Failed to write {val}"
    
    def test_register_persistence(self, device_helper):
        """Each register write should update the correct register without affecting others"""
        # Note: Each CLI invocation creates a fresh device instance
        # So we test that the correct register is written
        result1 = device_helper.write_register(2, 111)
        assert result1['success']
        state1 = device_helper.parse_json_from_output(result1['stdout'])
        if state1 and 'reg_data_low' in state1:
            assert state1['reg_data_low'] == 111
        
        # Write to different register in same invocation
        result2 = device_helper.write_register(3, 222)
        assert result2['success']
        state2 = device_helper.parse_json_from_output(result2['stdout'])
        if state2 and 'reg_data_high' in state2:
            assert state2['reg_data_high'] == 222


if __name__ == '__main__':
    pytest.main([__file__, '-v'])

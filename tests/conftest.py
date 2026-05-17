import pytest
import subprocess
import json
import os

class DeviceTestHelper:
    """Helper class to run the C device CLI and parse results"""
    
    def __init__(self, cli_path):
        self.cli_path = cli_path
        if not os.path.exists(cli_path):
            raise FileNotFoundError(f"Device CLI not found at {cli_path}")
    
    def run_command(self, *args):
        """Execute device CLI and return stdout/stderr"""
        try:
            result = subprocess.run(
                [self.cli_path] + list(args),
                capture_output=True,
                text=True,
                timeout=5
            )
            return {
                'returncode': result.returncode,
                'stdout': result.stdout,
                'stderr': result.stderr,
                'success': result.returncode == 0
            }
        except subprocess.TimeoutExpired:
            return {
                'returncode': -1,
                'stdout': '',
                'stderr': 'Command timed out',
                'success': False
            }
        except Exception as e:
            return {
                'returncode': -1,
                'stdout': '',
                'stderr': str(e),
                'success': False
            }
    
    def parse_json_from_output(self, output):
        """Extract JSON from command output"""
        lines = output.split('\n')
        for line in lines:
            if line.strip().startswith('{'):
                try:
                    return json.loads(line)
                except json.JSONDecodeError:
                    pass
        return None
    
    def init_device(self):
        """Initialize a new device"""
        return self.run_command('init')
    
    def read_register(self, reg_id):
        """Read from a register"""
        return self.run_command('read', str(reg_id))
    
    def write_register(self, reg_id, value):
        """Write to a register"""
        return self.run_command('write', str(reg_id), str(value))
    
    def activate_device(self):
        """Activate the device"""
        return self.run_command('activate')
    
    def validate_state(self):
        """Validate device state"""
        return self.run_command('validate')
    
    def get_state(self):
        """Get current device state as JSON"""
        return self.run_command('state')


@pytest.fixture(scope="session")
def firmware_binary():
    """Provide path to compiled firmware binary"""
    cli_path = os.path.join(
        os.path.dirname(__file__),
        '..',
        'firmware',
        'device_cli'
    )
    return cli_path


@pytest.fixture
def device_helper(firmware_binary):
    """Provide device test helper instance"""
    return DeviceTestHelper(firmware_binary)

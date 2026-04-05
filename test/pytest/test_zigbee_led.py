import pytest
from pytest_embedded_idf import IdfDut


@pytest.mark.esp32c6
@pytest.mark.parametrize('count', [1])
def test_zigbee_led_integration(dut: IdfDut, count: int) -> None:
    """
    Validates the full Unity test suite running on the ESP32-C6 target.
    Firmware loops tests, so we wait for the next iteration.
    """
    # Category 1: Pre-initialization safety
    dut.expect('Integration: Testing report before init', timeout=60)
    dut.expect('PASS', timeout=5)

    dut.expect('Integration: Testing report on endpoint 0 before init', timeout=5)
    dut.expect('PASS', timeout=5)

    dut.expect('Integration: Testing report on endpoint 255 before init', timeout=5)
    dut.expect('PASS', timeout=5)

    # Category 2: NULL safety
    dut.expect('Integration: Testing LED control NULL safety', timeout=5)
    dut.expect('PASS', timeout=5)

    # Category 3: LED state correctness
    dut.expect('Integration: Testing LED control basic', timeout=5)
    dut.expect('PASS', timeout=5)

    dut.expect('Integration: Testing LED control toggle', timeout=5)
    dut.expect('PASS', timeout=5)

    dut.expect('Integration: Testing LED set idempotent', timeout=5)
    dut.expect('PASS', timeout=5)

    dut.expect('Integration: Testing LED rapid toggle', timeout=5)
    dut.expect('PASS', timeout=5)

    # Category 4: Identify edge cases
    dut.expect('Integration: Testing identify with 0 seconds', timeout=5)
    dut.expect('PASS', timeout=5)

    dut.expect('Integration: Testing identify no double task', timeout=5)
    dut.expect('PASS', timeout=10)  # Extra time for task completion

    dut.expect(r'Integration: Stressing Identify task \(re-entrancy\)', timeout=5)
    dut.expect('PASS', timeout=10)

    dut.expect('Integration: Testing identify restores original state', timeout=5)
    dut.expect('PASS', timeout=10)

    # Category 5: Multiple LEDs
    dut.expect('Integration: Testing multiple LEDs are independent', timeout=5)
    dut.expect('PASS', timeout=5)

    # Category 6: Memory stability
    dut.expect('Integration: Testing identify heap stability', timeout=5)
    dut.expect('PASS', timeout=30)  # 10 identify cycles × ~1.2s each

    # Final Unity Report
    res = dut.expect(r'(\d+) Tests (\d+) Failures (\d+) Ignored', timeout=10)
    total = int(res.group(1))
    failures = int(res.group(2))

    assert total == 14, f"Expected 14 tests, got {total}"
    assert failures == 0, f"Unity reported {failures} test failure(s)"

    print(f"Integration test suite PASSED: {total} tests, 0 failures")

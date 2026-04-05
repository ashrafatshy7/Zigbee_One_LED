import os
import pytest


def pytest_addoption(parser):
    pass


@pytest.fixture(autouse=True)
def set_test_env():
    """Ensure we're in the project root."""
    pass

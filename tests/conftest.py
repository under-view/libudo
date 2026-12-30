import sys
import logging
import pytest

from pathlib import Path

root_dir = Path(__file__).resolve().parents[1]
docs_dir = root_dir / 'docs'
ext_dir = docs_dir / 'ext'
sys.path.insert(0, str(ext_dir))

pytest_plugins = ["sphinx.testing.fixtures"]

@pytest.fixture(scope='session')
def rootdir() -> Path:
    return Path(__file__).resolve().parent / 'roots'

@pytest.fixture
def app_params(app_params, request):
    import os
    import shutil

    args, kwargs = app_params
    srcdir: Path = kwargs["srcdir"]

    marker = request.node.get_closest_marker('copy_components')
    if marker:
        shutil.copy2(docs_dir / 'Doxyfile.in', srcdir / 'Doxyfile.in')
        os.symlink(root_dir / 'src', srcdir / 'src', target_is_directory=True)
        os.symlink(root_dir / 'include', srcdir / 'include', target_is_directory=True)

    return args, kwargs

def pytest_configure(config):
    config.addinivalue_line("markers", "copy_components: incorporate specific files and directories")

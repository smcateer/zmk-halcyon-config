"""Compile the production settings migration against a mocked Zephyr store."""
from pathlib import Path
import subprocess
import tempfile

root=Path(__file__).resolve().parents[1]
with tempfile.TemporaryDirectory() as tmp:
    for name in ("zephyr/init.h","zephyr/kernel.h","zephyr/logging/log.h",
                 "zephyr/settings/settings.h","zmk/keymap.h"):
        header=Path(tmp)/name
        header.parent.mkdir(parents=True,exist_ok=True)
        header.touch()
    exe=Path(tmp)/"migration-test"
    subprocess.run(["cc","-std=c11","-Wall","-Wextra","-Werror","-I",tmp,
                    str(root/"tests/layout_migration_test.c"),"-o",str(exe)],check=True)
    subprocess.run([str(exe)],check=True)

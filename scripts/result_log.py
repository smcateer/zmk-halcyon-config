"""Open private, non-overwriting result logs owned by the invoking user."""
from datetime import datetime
import os
from pathlib import Path

LOG_DIR = Path("logs")


def sudo_owner():
    if os.geteuid() != 0 or not {"SUDO_UID", "SUDO_GID"} <= os.environ.keys():
        return None
    uid, gid = int(os.environ["SUDO_UID"]), int(os.environ["SUDO_GID"])
    if min(uid, gid) < 0:
        raise ValueError("Invalid sudo user or group ID")
    return uid, gid


def open_result_log(test_type):
    stamp = datetime.now().strftime("%Y%m%d%H%M%S")
    path = LOG_DIR / f"{stamp}-{test_type}.jsonl"
    owner = sudo_owner()
    LOG_DIR.mkdir(mode=0o700, exist_ok=True)
    directory = os.open(LOG_DIR, os.O_RDONLY | os.O_DIRECTORY | os.O_NOFOLLOW)
    try:
        # Also repair a log directory created by earlier versions under sudo.
        if owner is not None and os.fstat(directory).st_uid == 0:
            os.fchown(directory, *owner)
        out = open(path, "x", encoding="utf-8",
                   opener=lambda name, flags: os.open(path.name, flags, 0o600, dir_fd=directory))
        try:
            if owner is not None:
                os.fchown(out.fileno(), *owner)
        except OSError:
            out.close()
            raise
        return out
    finally:
        os.close(directory)

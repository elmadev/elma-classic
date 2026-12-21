import json
import struct
import shutil
import zipfile
from dataclasses import dataclass
from pathlib import Path


# Configuration

VERSION = {
    "major": 1,
    "minor": 4,
    "patch": 0,
    "beta": 1,
}

VERSION_STRING = f"{VERSION['major']}.{VERSION['minor']}.{VERSION['patch']}"
if VERSION["beta"]:
    VERSION_STRING += f".beta{VERSION['beta']}"

OUTPUT_FILE = f"eol_update_{VERSION_STRING}.zip"


@dataclass
class UpdateFile:
    filename: str
    overwrite: bool


FILES = [
    UpdateFile("elma.exe", True),
    UpdateFile("resources/gravarrow.bmp", False),
    UpdateFile("resources/large.abc", False),
    UpdateFile("resources/medium.abc", False),
    UpdateFile("resources/small.abc", False),
]


METADATA_ID = 0x5200


def create_extra_field(field_id: int, data: bytes) -> bytes:
    """Create a ZIP Extra Field."""
    return struct.pack("<HH", field_id, len(data)) + data


def create_file_metadata(file: UpdateFile) -> bytes:
    """Serialize per-file metadata."""
    data = json.dumps({
        "overwrite": file.overwrite,
    }).encode("utf-8")

    return create_extra_field(METADATA_ID, data)


def create_archive_metadata() -> bytes:
    """Serialize archive-wide metadata."""
    return json.dumps({
        "version": VERSION,
    }).encode("utf-8")


def create_zip():
    with zipfile.ZipFile(
        OUTPUT_FILE,
        "w",
        compression=zipfile.ZIP_DEFLATED,
        compresslevel=9,
    ) as archive:

        # Add archive-wide metadata
        archive.comment = create_archive_metadata()

        # Add files
        for file in FILES:
            source = Path(file.filename)

            if not source.is_file():
                raise FileNotFoundError(source)

            info = zipfile.ZipInfo(source.as_posix())
            info.compress_type = zipfile.ZIP_DEFLATED
            info.extra = create_file_metadata(file)

            # Stream file contents into the archive
            with source.open("rb") as src:
                with archive.open(info, "w") as dst:
                    shutil.copyfileobj(src, dst)

            print(f"Added: {file.filename}")


if __name__ == "__main__":
    create_zip()
    print(f"Created {OUTPUT_FILE}")

import json
import os
import struct
import shutil
import sys
import zipfile
from dataclasses import asdict, dataclass
from pathlib import Path


@dataclass
class Version:
    major: int
    minor: int
    patch: int
    beta: int

    def __str__(self):
        version = f"{self.major}.{self.minor}.{self.patch}"
        if self.beta:
            version += f".beta{self.beta}"
        return version

    def to_dict(self):
        return asdict(self)


@dataclass
class UpdateFile:
    filename: str
    overwrite: bool


MINIMUM_VERSION = Version(1, 3, 0, 0)
CURRENT_VERSION = Version(0, 0, 0, 0)

FILES = [
    UpdateFile("elma.exe", True),
    UpdateFile("resources/gravarrow.bmp", False),
    UpdateFile("resources/large.abc", False),
    UpdateFile("resources/medium.abc", False),
    UpdateFile("resources/small.abc", False),
]


ZIP_EOL_METADATA_ID = 0x7375


def create_extra_field(field_id: int, data: bytes) -> bytes:
    """Create a ZIP Extra Field."""
    return struct.pack("<HH", field_id, len(data)) + data


def create_file_metadata(file: UpdateFile) -> bytes:
    """Serialize per-file metadata."""
    data = json.dumps({
        "overwrite": file.overwrite,
    }).encode("utf-8")

    return create_extra_field(ZIP_EOL_METADATA_ID, data)


def create_archive_metadata() -> bytes:
    """Serialize archive-wide metadata."""
    return json.dumps({
        "minimum_version": MINIMUM_VERSION.to_dict(),
        "version": CURRENT_VERSION.to_dict(),
    }).encode("utf-8")


def create_zip():
    output_file = f"eol_update_{CURRENT_VERSION}.zip"
    with zipfile.ZipFile(
        output_file,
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

    print(f"Created {output_file}")


if __name__ == "__main__":
    if len(sys.argv) != 6:
        sys.exit(
            "Usage: create_update.py "
            "<working_directory> <major> <minor> <patch> <beta>")

    os.chdir(sys.argv[1])

    CURRENT_VERSION.major = int(sys.argv[2])
    CURRENT_VERSION.minor = int(sys.argv[3])
    CURRENT_VERSION.patch = int(sys.argv[4])
    CURRENT_VERSION.beta = int(sys.argv[5])

    create_zip()

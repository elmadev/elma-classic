import sys
import shutil
from pathlib import Path


def copy_folder(source: str, destination: str, overwrite: bool):
    source_path = Path(source)
    destination_path = Path(destination)

    if not source_path.is_dir():
        raise NotADirectoryError(f"Source directory does not exist: {source}")

    shutil.copytree(
        source_path,
        destination_path,
        dirs_exist_ok=True,
        copy_function=shutil.copy2 if overwrite else copy_file_no_overwrite,
    )


def copy_file_no_overwrite(source, destination):
    if not Path(destination).exists():
        shutil.copy2(source, destination)
    return destination


if __name__ == "__main__":
    if len(sys.argv) != 4:
        print("Usage: copy.py <source> <destination> <overwrite: true|false>")
        sys.exit(1)

    source = sys.argv[1]
    destination = sys.argv[2]
    overwrite = sys.argv[3].lower() == "true"

    copy_folder(source, destination, overwrite)

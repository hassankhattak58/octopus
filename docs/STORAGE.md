# Storage and update lifecycles

Current flash layout in [`firmware/partitions.csv`](../firmware/partitions.csv):

| Partition | Offset | Size | Purpose |
| --- | --- | --- | --- |
| NVS | `0x9000` | `0x6000` | BLE stack data and `octopus_cfg/settings` preferences |
| PHY init | `0xf000` | `0x1000` | Radio calibration data |
| Factory app | `0x10000` | `0x170000` | One firmware image |
| scripts LittleFS | `0x180000` | `0x80000` | Demonstration text files |

The partition map occupies the first 2 MiB of flash. No OTA data or second
app slot exists. The board's actual flash capacity and recovery mechanism
must be verified before designing OTA partitions. Do not flash a proposed OTA
table onto an existing device without a migration and recovery test.

Settings updates use the local COM console and `nvs_set_str`/`nvs_commit`;
they do not touch the app or LittleFS partition. A normal `idf.py flash`
preserves NVS, but `idf.py erase-flash`, a partition-table migration, or an
NVS incompatibility can erase settings. Back up settings with the CLI first.
The firmware does not automatically erase NVS on init errors.

Script updates write the complete LittleFS scripts partition. The uploader
builds the image from local `scripts/*.txt` and the chosen payload. Other
files that exist only on the device are **not** preserved by this whole
partition operation. The firmware currently treats that partition as a
catalog of local demonstrations, not a general writable user filesystem.
The `scripts/examples/` directory contains reference examples; the script
catalog selects only root-level `.txt` files. A full firmware flash may include
the example directory in its LittleFS image, while script-only upload tools
stage root-level `.txt` files only. A future storage manager needs
file-level authenticated updates and backup/restore before supporting
device-originated user files.

NVS is the authoritative settings store. LittleFS is authoritative for
scripts. `config/settings.json` is an editable template and can be used as a
manual settings backup; it is not embedded as a second active copy. OTA
updates and rollback are deferred until a new partition layout is reviewed.

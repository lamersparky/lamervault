LAMERVAULT 1.0.0
================

Portable C++20 password vault for Linux thumbdrives.

IMPORTANT SECURITY MODEL
------------------------
LamerVault deliberately does NOT encrypt the vault and does NOT use a master
password. It applies a fixed, reversible obfuscation transform to the data file
so the contents are not immediately readable as plain JSON in a text editor.
This is NOT encryption and provides NO meaningful protection against someone
who obtains the vault file and the program. Do not treat it as secure storage
against theft, malware, or another person with access to the drive.

The application attempts to set the vault file to owner read/write (0600) on
filesystems that support Unix permissions. FAT32/exFAT and some shared drives
do not enforce Unix file permissions. Physical control of the thumbdrive is
therefore essential. No master password or recovery key can be forgotten.

PORTABLE LAYOUT
---------------
Keep these together on the thumbdrive:
  lamervault          compiled application
  lamervault.dat      created automatically when first saving an entry

By default the data file is created beside the executable, not in the current
working directory. You can override this with --vault PATH.

RUN
---
  ./lamervault

OPTIONS
-------
  --help             Show command-line options
  --version          Show version
  --vault PATH       Choose a vault file
  --import FILE      Import a .csv or .json browser export and exit
  --list             List labels, URLs and usernames (never passwords)
  --self-test        Run internal checks

BROWSER IMPORT
--------------
CSV imports support common Chrome and Firefox export headers, including:
  name,url,username,password
  url,username,password,httpRealm,formActionOrigin,...

JSON imports support common plaintext credential objects containing fields such
as name/title, url/origin/hostname, username/user, and password/pass.

Firefox's internal logins.json normally contains NSS-encrypted username and
password fields tied to the Firefox profile. LamerVault intentionally does not
attempt to decrypt those profile records. Use Firefox's built-in password
export to CSV instead. The CSV export contains plaintext passwords; handle it
carefully and delete the temporary export when finished.

CSV EXPORT
----------
The application's CSV export is plaintext and requires typing EXPORT to
confirm. Keep exported CSV files private and remove them when no longer needed.

BUILD FROM SOURCE
-----------------
  g++ -std=c++20 -O2 -Wall -Wextra -Wpedantic lamervault.cpp -o lamervault

Or use CMake:
  cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
  cmake --build build -j

No third-party libraries are required.

THUMB DRIVE NOTES
-----------------
Use a filesystem suitable for the target OS. Safely eject the drive after
closing the program. Do not unplug it during a save. Keep a separate backup of
the obfuscated .dat file if you cannot afford to lose the entries. A backup is
still reversible and is not protected by encryption.

RELEASE BINARY
--------------
The supplied Linux x86_64 release executable is statically linked. It does not
need a separately installed C++ runtime or third-party shared libraries.

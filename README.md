# ohbobispft — terminal planner

ohbobispft is a command-line planner. A plan covers a day, a week, a month, or a year.
The app has an interactive terminal user interface (TUI) viewer that shows plans in a grid.

## Requirements

- A C11 compiler. The project builds with GCC 14.
- GNU Make.
- Linux. The app uses `termios`, `poll`, and `ioctl`.
- An editor for the plan text. See [Editor](#editor).

## Build and install

1. Clone the repository and go to its directory.

   ```sh
   git clone https://github.com/lstbob/bobispft.git
   cd bobispft
   ```

2. Build the binary.

   ```sh
   make
   ```

3. Install the binary to `~/.local/bin`. The default value of `PREFIX` is `~/.local`.

   ```sh
   make install
   ```

4. Optional. Install the binary system-wide.

   Caution: The system-wide install needs `sudo` privileges.

   ```sh
   make install PREFIX=/usr/local   # system-wide; needs sudo
   ```

### Add the binary to PATH

Make sure that `~/.local/bin` is in `PATH`. Add this line to `~/.zshrc` or `~/.bashrc`:

```sh
export PATH="$HOME/.local/bin:$PATH"
```

Run this command to check the installation:

```sh
ohbobispft --version
```

Run `make uninstall` to remove the binary.

### Launcher

A separate `ohbobi` shell script runs the app family. That script is not in this repository.

- `ohbobi p ...` runs `ohbobispft ...`.
- `ohbobi d ...` runs `ohbobidft ...`.

Both forms take the same arguments. The `--help` text uses the `ohbobi p` / `ohbobi d` form.

## Usage

### Create a plan

```sh
ohbobispft np
```

The app asks for a date. The default date is tomorrow for a day plan. For a week, month, or year plan, the default is the current week, month, or year.

Then the app asks for a title. The title can be 127 bytes at most. Then the app opens your editor to write the plan text.

If a plan already exists, the app shows the plan. It then asks whether to overwrite it.

If the saved file is damaged, the app prints this warning and still asks:

```text
warning: the saved plan for <label> is damaged and cannot be shown
```

Use these flags to choose the scope of the plan:

| Flag | Scope |
|---|---|
| (none) | Day |
| `-w` | Week, starting Sunday |
| `-m` | Month |
| `-y` | Year |
| `-d DATE` | Date of the plan. See [Date formats](#date-formats). |

```sh
ohbobispft np -w       # weekly plan (current week, starting Sunday)
ohbobispft np -m       # monthly plan (current month)
ohbobispft np -y       # yearly plan  (current year)
ohbobispft np -d 2026-06-28
```

### View plans

Start the viewer with either command:

```sh
ohbobispft
ohbobispft sp
```

Start the viewer at a specific date:

```sh
ohbobispft sp -d 2026-06-17
```

The viewer starts in the daily view. The views are daily, weekly, monthly, and yearly.

- Weekly view: 7 columns with the day plan titles. The header shows the week plan title.
- Monthly view: a calendar. Days with a day plan are highlighted. The header shows the month plan title.
- Yearly view: a 4 × 3 grid of months. Months with a month plan are highlighted.

Use these keys in the viewer:

| Key | Action |
|---|---|
| `i` | Next view |
| `n` | Next period (day, week, month, or year) |
| `N` | Previous period (day, week, month, or year) |
| `←` / `→` | Previous or next day (daily view) or week (weekly view) |
| `e` | Edit the plan for the current view. Create it if it does not exist. |
| `q` or `Esc` | Quit |

`Ctrl+C` also restores the terminal.

The viewer needs an interactive terminal. If stdin is not a terminal, the app prints `error: the viewer needs an interactive terminal` and exits with code 1.

### Edit a plan

```sh
ohbobispft ep
ohbobispft ep -d 2026-06-28
ohbobispft ep -w
ohbobispft ep -m
ohbobispft ep -y
```

Only the text changes. The title does not change.

### Date formats

Use one of these formats for `-d` and for the date prompt:

- `2026-06-17`
- `June 17, 2026`
- `17 Jun 2026`
- `today`
- `tomorrow`
- `next monday` (any weekday, full or 3-letter name, for example `next mon`)

Follow these rules:

- The year must be from 2020 to 2099.
- Text after the date makes the date invalid.
- If the `-d` value is invalid, the app prints `error: could not parse date '<value>'` and exits with code 1.

### Exit codes

| Code | Meaning |
|---|---|
| 0 | Success |
| 1 | Error, cancelled save, or nothing to edit |

## Configuration

### Editor

The app uses the first of these that is set or found:

1. `$VISUAL`
2. `$EDITOR`
3. `nvim` or `vim` from `PATH`
4. `vi`

The editor value can have arguments. For example:

```sh
export EDITOR="code --wait"
```

The app writes the plan text to a temporary file. The app uses `$TMPDIR` only when it is an absolute path. Otherwise the app uses `/tmp`. The file has mode 0600. The app deletes the file after the editor closes. The text can be 1 MiB at most.

### Data directory

The app uses the first of these paths that applies:

1. `BOBISPFT_DATA_DIR`, if set.
2. `$XDG_DATA_HOME/bobispft`, if `XDG_DATA_HOME` is an absolute path. The XDG Base Directory specification (XDG) defines this location.
3. `~/.local/share/bobispft`.

The app creates missing directories with mode 0700. The app refuses a data directory that another user owns. The `--help` text prints the data directory on its last line.

### Migration from version 0.1.0

Version 0.1.0 kept the files in `data/` below the current working directory. Run this command in the directory that contains `data`:

```sh
mkdir -p ~/.local/share/bobispft && mv data/*.bobip ~/.local/share/bobispft/
```

## Security

The app treats every file in the data directory as untrusted input.

- Files are written atomically. The app writes a temporary file with mode 0600, calls `fsync`, and then renames the file. A crash does not leave a half-written plan.
- New files have mode 0600. The data directory has mode 0700.
- The loader does not follow symbolic links (`O_NOFOLLOW`). It accepts only regular files. It rejects files larger than the header plus 1 MiB.
- The loader checks the magic number, the version, the checksum, and the scope (planner only).
- The loader checks the date, the match between the stored date and the file name, and the exact content length.
- The app removes terminal control characters (ESC, C0 and C1 controls, DEL) from titles and text when it saves and when it loads. A file cannot change your terminal with escape sequences. Tab and newline stay.
- The XOR-8 checksum (a one-byte check value made with the exclusive OR operation) finds accidental damage only. It does not protect against a person who can write to the data directory.

Report a security problem with a private GitHub security advisory. Do not open a public issue:

`https://github.com/lstbob/bobispft/security/advisories/new`

## File format

A plan file is a binary file with the extension `.bobip`. All integers are little-endian.

| Offset | Size | Field |
|---|---|---|
| 0 | 4 | magic `0x504C414E` |
| 4 | 1 | version `1` |
| 5 | 1 | checksum: XOR of bytes 6 to the end |
| 6 | 1 | scope: 0 day, 1 week, 2 month, 3 year |
| 7 | 12 | year, month, day (3 × int32) |
| 19 | 128 | title, NUL-padded |
| 147 | 4 | content length (uint32) |
| 151 | n | content |

The app uses these file names:

- Day: `d-YYYY-MM-DD.bobip`
- Week: `w-YYYY-MM-DD.bobip` (the Sunday that starts the week)
- Month: `m-YYYY-MM.bobip`
- Year: `y-YYYY.bobip`

## Development

### Tests

Run the unit tests for every module:

```sh
make test
```

Run the same tests with AddressSanitizer (ASan) and UndefinedBehaviorSanitizer (UBSan):

```sh
make test-asan
```

Caution: The storage tests set `BOBISPFT_DATA_DIR=data`. They use the `data` directory inside the repository and delete their files. Do not keep your plans in that directory.

### Build hardening

The Makefile uses these flags:

- Warnings: `-Wall -Wextra -Wpedantic -Werror -Wformat=2 -Wshadow -Wvla`
- Fortify source, level 2: `_FORTIFY_SOURCE=2`
- Stack protector: `-fstack-protector-strong`
- Position-independent executable (PIE)
- Full RELRO (relocation data is read-only after the program loads): `-z relro -z now`

### Project structure

```
├── main.c              Command-line entry point
├── core/               Dates, plans, storage, input, editor
│   ├── include/
│   ├── src/
│   └── tests/
└── renderer/           Terminal UI (raw mode, keys, grids)
    ├── include/
    ├── src/
    └── tests/
```

## Sources

- XDG Base Directory Specification: https://specifications.freedesktop.org/basedir-spec/latest/ (data directory order).
- GitHub documentation, "Privately reporting a security vulnerability": https://docs.github.com/en/code-security/security-advisories/guidance-on-reporting-and-writing-information-about-vulnerabilities/privately-reporting-a-security-vulnerability
- All other content comes from the source code of this repository (version 0.2.0).

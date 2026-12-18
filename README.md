# SafePath - Public Transport & Safety System (integrated project)

One program with four roles: **Passenger, Driver, Police, Admin**. All roles share the same
data files, so what one role does is immediately visible to the others.

## Files

| File | Purpose |
|---|---|
| `main.c` | The only `main()`. Role-selection menu. |
| `shared.c / shared.h` | Data structures, global data, file load/save, input helpers, SHA-256 password hashing, common registration + login. |
| `reports.c / reports.h` | Safety reports and emergency reports (used by all four roles). |
| `passenger.c / .h` | Passenger module. |
| `driver.c / .h` | Driver module. |
| `police.c / .h` | Police module. |
| `admin.c / .h` | Admin module (three management panels). |
| `chatbot.c / .h` | Help chatbot: AI through an API, with the built-in keyword assistant as fallback. |
| `data/` | All data files (created automatically). |
| `build.bat`, `.vscode/tasks.json` | Build helpers. |

## Compile (MinGW GCC 6.3, Windows)

```
gcc -std=gnu99 -Wall -Wextra -o SafePath.exe main.c shared.c reports.c chatbot.c passenger.c driver.c police.c admin.c
```

## Run in Visual Studio Code

1. `File > Open Folder...` and choose the `SafePath` folder.
2. Open the terminal: `Terminal > New Terminal` (use this terminal, NOT the "Debug Console").
3. Build: press `Ctrl+Shift+B` (runs the task "Build SafePath"), or type the command above, or run `build.bat`.
4. Run: `.\SafePath.exe`

Always start the program from the `SafePath` folder, because the `data` folder is found relative to it.

## First use

There is no pre-made data. Suggested order:

1. **Admin** -> Registration, then login. Add buses (`Manage Passenger > Manage buses`), routes
   (`Manage Passenger > Manage routes and fares`), and safety guidelines.
2. **Driver** -> register. Then the admin assigns a bus (`Manage Driver > Manage buses and assign drivers`).
3. **Passenger** -> register, then search routes, book tickets, report, etc.
4. **Police** -> register, then review reports and emergency reports.

Menu summary: Main menu: 1 Passenger, 2 Driver, 3 Police, 4 Admin, 5 Exit.
Admin dashboard: 1 Manage Passenger, 2 Manage Driver, 3 Manage Police, 4 Logout.
Police and admin registration need a password of at least 6 characters (with confirmation).

## AI chatbot setup

The chatbot (Passenger menu option 13) sends questions to the Anthropic Messages API using
`curl`, which is included with Windows 10 (version 1803+) and Windows 11. Check with `curl --version`.
No extra C library is needed.

Give it your API key in **one** of two ways:

**A. Environment variable** (PowerShell, then restart VS Code):
```
setx ANTHROPIC_API_KEY "your-key-here"
```
**B. File** `data/api_key.txt` (plain text):
```
your-key-here
claude-sonnet-5-5
```
Line 1 is the key. Line 2 (optional) is the model name. You can also set `SAFEPATH_MODEL`.
The environment variable wins over the file. Keep the key private; do not share `api_key.txt`.

- With a key: the banner shows `AI mode`. Follow-up questions use the last 3 exchanges for context.
- Without a key, or if the internet/API fails: the original built-in keyword assistant answers instead,
  and a short message explains why.
- `SAFEPATH_API_URL` (optional) changes the API address (for a proxy or testing).

## Existing data from the old modules

Copy your old `.dat` files into `data/` (with SafePath closed). The file formats are unchanged.
Old accounts that still had a plain-text password are upgraded to a secure hash on first login.

# murmurd

Tiny Linux daemon that watches directories & moves new files matching glob pattern to another dir. Never overwrites existing files; won't move file if same name already exists in destination directory.

# requirements

- POSIX system
- compiler

# build

if you use make:

`make`

If you do not:

`gcc -std=11 -O2 main.c config.c -o mur`

NixOS: `nix develop && make`

# conf
The config is read from `config.conf` in the current working directory. You can change its path editing `CONFIG_PATH` in `main.c`.
One rule per line, fields reparated by a tab:
```
# Move PDFs from Downloads to Papers
/home/username/Downloads\t*DOI:*.pdf\t/home/username/Papers
```
notes: 
- Use only absolute paths, `~` is not expanded
- Rules are checked in config order. The first match winds
- no match to files started with `.`

# known issues

- no handling of source directories deleted at runtime
- no handling config updates at runtime
- destination on a different filesystem is not supported

ps. made with love as an inotify ex for personal use

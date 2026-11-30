# orca Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or
> superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** a light, single-window, single-page Qt WebEngine browser named orca, installed as an Arch package and
set as the default browser.

**Architecture:**

- C++ with Qt Widgets: one `Window` holds a toolbar and one `QWebEngineView`.
- The logic lives in small QObject/value classes that know nothing of the window, so Qt Test can drive them
  offscreen with temp directories: input to URL, the blocklist, the stores, config, theme, and download names.
- `Page` subclasses `QWebEnginePage` to turn new-tab and new-window requests into a load in place, and sign-in
  popups into a temporary panel.

**Tech Stack:** Qt 6.12 base, Qt WebEngine 6.11.2 (Chromium 140), Qt Widgets, Qt SVG, QtDBus, qmake6, make, g++,
makepkg.

**Spec:** `docs/superpowers/specs/2026-11-29-orca-browser-design.md`

## Global Constraints

- **Layout** follows Omarchy's app conventions:
  - `orca.pro`
  - `bin/build`, which runs qmake6 and make into `build/orca`
  - `bin/test`, which builds and runs `tests/orca_tests` with `QT_QPA_PLATFORM=offscreen`
  - `bin/install`, which runs `makepkg -fsi` in `pkgbuild/`
  - a flat `src/`
  - `pkgbuild/PKGBUILD`, `pkgbuild/orca.desktop`, `pkgbuild/orca.svg`
  - no CMake and no generated files committed
- **Tests** compile `../src/*.cpp` except `main.cpp` straight in, and pass temp directories to anything that reads
  the disk.
- **Paths:**
  - config: `~/.config/orca/config.json`
  - data: `~/.local/share/orca/`, which holds `profile/`, `bookmarks.json`, `history.json`, and `sites.json`
  - cache: `~/.cache/orca/`, which holds the HTTP cache and `blocklist.txt`
- **Defaults:**
  - search `https://duckduckgo.com/?q=%s`
  - home `orca://home`
  - downloads in `~/Downloads`
  - HTTP cache capped at 200 MB
  - blocklist `https://raw.githubusercontent.com/StevenBlack/hosts/master/hosts`, refreshed when older than 7 days
- **One page:** `Page::createWindow` never creates a second `Window`.
- **No dialogs for downloads**, and file choosing goes through no `QFileDialog`. The one exception is "save page",
  which uses a fixed name in `~/Downloads`.
- **App id:** `QApplication::setDesktopFileName("orca")`.
- **Comments** explain why, in full sentences. Commits are short and imperative, and end with
  `Co-Authored-By: Claude Opus 5.5 <noreply@anthropic.com>`.

## Review Focus

These are the inputs most likely to bite a user without a task's test covering them. Each one has a test added to
its task.

1. Address-bar text that looks like a host but is a search ("hello world", "c++", "what.is"), and hosts with no dot
   (`localhost:8080`). These are Task 1's test cases.
2. Hosts-file noise in the blocklist: comments, the `0.0.0.0 0.0.0.0` line, `localhost`, uppercase, and trailing
   comments. A blocked parent must block its subdomains but not unrelated hosts that share a suffix (`notads.com`
   when `ads.com` is listed). This is Task 2.
3. A missing or corrupt JSON store or config must start empty, or with defaults, and must not crash or overwrite
   the file. This is Task 3.
4. A download whose name already exists, or has no extension, or contains a `/`. This is Task 4.
5. A theme file that is missing, partial, or a dangling symlink during a theme switch: fall back to the last good
   colors. This is Task 5.

---

### Task 1: Skeleton, build scripts, and address-bar input

**Files:**
- Create: `orca.pro`, `bin/build`, `bin/test`, `src/input.h`, `src/input.cpp`, `src/main.cpp` (a minimal window
  that loads a URL), `tests/orca_tests.pro`, `tests/tst_orca.cpp`, `LICENSE` (MIT), `README.md`, `.gitignore`

**Interfaces:**
- Produces: `QUrl Input::resolve(const QString &text, const QString &searchTemplate)`.
  - Trimmed text containing a space is a search.
  - A scheme (`http:`, `https:`, `file:`, `orca:`, `about:`, `chrome:`, `view-source:`) is taken as is.
  - `localhost[:port][/…]`, an IPv4 address, or `host.tld[/…]` where the tld is letters and 2+ characters, becomes
    `https://…`. The exception is `localhost` and IPs, which get `http://`.
  - Anything else is a search, with `%s` replaced by the percent-encoded text.
  - Empty text gives an invalid `QUrl`.

- [ ] Step 1: write `tst_orca.cpp` `resolve_data`/`resolve` rows:

  | Input | Result |
  |---|---|
  | `"example.com"` | `https://example.com` |
  | `"example.com/a?b=1"` | `https://example.com/a?b=1` |
  | `"http://x.org"` | unchanged |
  | `"localhost:8080"` | `http://localhost:8080` |
  | `"192.168.0.77:8096"` | `http://192.168.0.77:8096` |
  | `"hello world"` | `https://duckduckgo.com/?q=hello%20world` |
  | `"c++"` | a search with `c%2B%2B` |
  | `"what.is"` | `https://what.is` (letters tld) |
  | `"file:///tmp/a.html"` | unchanged |
  | `"orca://home"` | unchanged |
  | `"  "` | invalid |

- [ ] Step 2: `bin/test`. Expected: it fails to build, because `input.h` is missing.
- [ ] Step 3: implement `Input::resolve`, `orca.pro` (`QT += widgets webenginewidgets svg dbus network`,
  `CONFIG += c++20`), the build and test scripts, and a `main.cpp` that shows a `QWebEngineView` on `argv[1]` or
  `orca://home`.
- [ ] Step 4: `bin/test`. Expected: all pass. `bin/build && build/orca https://example.com` shows the page.
- [ ] Step 5: commit "Start orca: build, tests, address-bar input".

### Task 2: Blocklist and request interceptor

**Files:** Create `src/blocklist.h/.cpp`. Test: `tests/tst_orca.cpp`.

**Interfaces:**
- Produces:
  - `class Blocklist { int load(const QString &hostsText); bool blocks(const QString &host) const; int size() const; }`
    - `load` returns how many domains were read.
    - `blocks` lowercases the host, then walks its parent domains (`a.b.ads.com` → `b.ads.com` → `ads.com` → `com`)
      against a `QSet<QString>`.
  - `class Interceptor : QWebEngineUrlRequestInterceptor`
    - The constructor takes `(const Blocklist*, std::function<bool(const QString &firstPartyHost)> allowed)`.
    - `interceptRequest` blocks when the request host is listed and the first-party host is not allowed.
    - It never blocks `NavigationTypeTyped` main-frame requests, so a site you type always loads.
    - It counts blocked requests per page load (`int blockedCount()`, `resetCount()`).
  - `class BlocklistUpdater : QObject`
    - `start(const QString &cachePath, const QUrl &source, int maxAgeDays)` loads the cached file at once and
      fetches when it is missing or older than 7 days.
    - It writes atomically with `QSaveFile` and emits `updated(int)`.

- [ ] Step 1: tests:
  - `blocklist_parses_hosts` covers comments, `0.0.0.0 0.0.0.0`, `127.0.0.1 localhost`, uppercase, inline
    `# comment`, and blank lines. Only real domains count.
  - `blocklist_blocks_subdomains`: `ads.com` blocks `x.ads.com` and `ADS.com`, but not `notads.com` or `com`.
  - `blocklist_empty_blocks_nothing`.
- [ ] Step 2: `bin/test`. Expected: it fails to build.
- [ ] Step 3: implement.
- [ ] Step 4: `bin/test`. Expected: pass.
- [ ] Step 5: commit "Block listed ad and tracker domains".

### Task 3: Stores: config, bookmarks, history, site settings

**Files:** Create `src/config.h/.cpp`, `src/store.h/.cpp`. Test: `tests/tst_orca.cpp`.

**Interfaces:**
- Produces:
  - `struct Config { QString home, search, downloads, blocklist; int cacheMB; static Config load(const QString &path); }`
    - Missing or bad JSON gives the defaults from Global Constraints, and the file is left untouched.
    - Unknown keys are ignored.
  - `class JsonFile`
    - `static QJsonDocument read(const QString &path, bool *ok)`
    - `static bool write(const QString &path, const QJsonDocument &)`, which writes atomically with `QSaveFile` and
      creates the directories.
    - A store that read a corrupt file keeps a `.bad` copy before its first write.
  - `class Bookmarks : QObject`
    - Methods: `Bookmarks(const QString &path)`, `bool has(const QUrl&) const`, `void toggle(const QUrl&, const
      QString &title)`, `void rename(const QUrl&, const QString&)`, `void remove(const QUrl&)`,
      `QList<Bookmark> all() const`, `int importChromium(const QString &bookmarksJsonPath)`.
    - The import walks `roots.*.children` recursively, adds only URLs not already present, and returns the number
      added. It emits `changed()`.
  - `class History`
    - Methods: `History(const QString &path)`, `void visit(const QUrl&, const QString &title)`,
      `QList<Visit> suggest(const QString &typed, int n) const`, `void clear()`.
    - It caps at 5000 entries, dropping the least recent, and saves at most every 5 s plus on destruction.
    - `suggest` matches text against the URL without its scheme or `www.`, and the title, case-insensitive.
      Prefix matches come first, then by visit count, then by recency.
    - It ignores `orca:` and `about:` URLs.
  - `class Sites`
    - Methods: `Sites(const QString &path)`, `double zoom(const QString &host) const` (default 1.0),
      `void setZoom(host, double)`, `int permission(host, int feature) const` (0 = ask, 1 = allow, 2 = deny),
      `void setPermission(host, int feature, int)`, `bool adsAllowed(host) const`, `void setAdsAllowed(host, bool)`.
  - `struct Bookmark { QUrl url; QString title; }` and `struct Visit { QUrl url; QString title; int count; qint64 last; }`.

- [ ] Step 1: tests:
  - `config_defaults_on_missing_and_bad` (bad file content is unchanged afterwards)
  - `config_reads_values`
  - `bookmarks_toggle_persist_rename`, which reloads from disk
  - `bookmarks_import_chromium`, using a fixture JSON with nested folders and a duplicate
  - `history_suggest_order`
  - `history_cap_and_clear`
  - `history_skips_internal`
  - `sites_persist`
  - `store_corrupt_file_kept_as_bad`
- [ ] Step 2: `bin/test`. Expected: it fails to build.
- [ ] Step 3: implement.
- [ ] Step 4: `bin/test`. Expected: pass.
- [ ] Step 5: commit "Keep bookmarks, history, site settings and config".

### Task 4: Downloads and desktop notifications

**Files:** Create `src/downloads.h/.cpp`, `src/notify.h/.cpp`. Test: `tests/tst_orca.cpp`.

**Interfaces:**
- Produces:
  - `QString Downloads::uniqueName(const QString &dir, const QString &suggested)`
    - It strips any path from the name.
    - An empty name becomes `download`.
    - An existing `a.tar.gz` gives `a (1).tar.gz`, then `a (2).tar.gz`. Only the first dot after a non-dot
      character starts the extension, and an extension is kept only if it is 1–5 alphanumeric characters per part.
  - `class Downloads : QObject`
    - Methods: `Downloads(const QString &dir)`, `void take(QWebEngineDownloadRequest*)`, which sets the directory
      and unique file name and accepts, and `QList<QWebEngineDownloadRequest*> items() const`.
    - Signals: `changed()` and `finished(QString path, bool ok)`.
  - `void Notify::send(const QString &title, const QString &body, const QString &icon = "orca")` goes over QtDBus
    to `org.freedesktop.Notifications.Notify`. It fails silently.

- [ ] Step 1: tests:
  - `unique_name_cases`: an existing `a.pdf` gives `a (1).pdf`; with `a.pdf` and `a (1).pdf` present it gives
    `a (2).pdf`; `a.tar.gz` gives `a (1).tar.gz`; `../../etc/passwd` gives `passwd`; empty gives `download`;
    `.bashrc` gives `.bashrc (1)` when it exists; `noext` gives `noext (1)`.
- [ ] Step 2: run. Expected: it fails to build.
- [ ] Step 3: implement.
- [ ] Step 4: run. Expected: pass.
- [ ] Step 5: commit "Save downloads to ~/Downloads with unique names".

### Task 5: Theme

**Files:** Create `src/theme.h/.cpp`. Test: `tests/tst_orca.cpp`.

**Interfaces:**
- Produces: `class Theme : QObject`.
  - `Theme(const QString &dir)` takes the directory holding `colors.toml`, which defaults to
    `~/.local/state/omarchy/current/theme`.
  - Colors: `QColor bg, bg2, fg, muted, accent, red, green, yellow`, built from `background`,
    `lighter_background`, `foreground`, `dark_foreground`, `accent`, `red`, `green`, and `yellow`, plus
    `bool dark` from `mode`.
  - `QString styleSheet() const` and `QPalette palette() const`.
  - Signal: `changed()`.
  - It watches the directory and the file, and re-arms the watch on each change, because a theme switch replaces
    the symlinks. Reloads are debounced by 200 ms.
  - A parse that finds no `background` keeps the previous colors. The first fallback is Tokyo Night.
  - `void Theme::parse(const QString &tomlText)` is public for tests. It reads only `key = "#rrggbb"` lines.

- [ ] Step 1: tests:
  - `theme_parses_colors_toml`, using the Tokyo Night values from the real file: `background` `#1a1b26` and
    `accent` `#7aa2f7`
  - `theme_partial_keeps_previous`
  - `theme_missing_dir_uses_fallback`
  - `theme_reload_on_file_change`, which writes a new file in a temp dir and waits up to 2 s for `changed()`
- [ ] Step 2: run. Expected: it fails to build.
- [ ] Step 3: implement.
- [ ] Step 4: run. Expected: pass.
- [ ] Step 5: commit "Follow the Omarchy theme".

### Task 6: Page: one page, popups as a panel, and certificate errors

**Files:** Create `src/page.h/.cpp`. Test: `tests/tst_orca.cpp`.

**Interfaces:**
- Produces:
  - `static bool Page::opensPanel(QWebEnginePage::WebWindowType)` returns true only for `WebDialog`, which is a
    script `window.open` with popup features.
  - `class Page : QWebEnginePage` takes `(QWebEngineProfile*, QObject *parent)`.
    - `createWindow(type)`:
      - When `opensPanel` is true, it makes a panel `Page` and emits `popup(Page*)`.
      - Otherwise it returns a hidden `Catcher` page. On its first `urlChanged` the Catcher emits `catch(QUrl)`
        and deletes itself, and the `Window` then loads that URL in the main page.
    - `certificateError` is deferred, and the window shows its bar: "Not secure: <description>" with "Go back"
      and "Proceed once".
    - Signal: `permissionAsked(QWebEnginePermission)`. This is Qt 6.8+'s API, `permissionRequested`.

- [ ] Step 1: tests:
  - `opens_panel_only_for_dialogs` covers all four types.
  - `catcher_forwards_first_url`: a `Catcher` with an offscreen profile loads `data:text/html,x`, and
    `catch(QUrl)` fires with that URL within 5 s.
- [ ] Step 2: run. Expected: it fails to build.
- [ ] Step 3: implement.
- [ ] Step 4: run. Expected: pass. If WebEngine cannot start offscreen in tests, mark the catcher test
  `QSKIP("needs a display")` when `QT_QPA_PLATFORM=offscreen` fails to render, and ledger it.
- [ ] Step 5: commit "Keep one page: new tabs load in place, sign-in popups open as a panel".

### Task 7: The window

**Files:** Create `src/window.h/.cpp`, `src/icons.qrc`, `src/icons/*.svg`, `src/home.h/.cpp` (an `orca://` scheme
handler). Rewrite `src/main.cpp`.

**Interfaces:**
- Consumes: everything above.
- Produces: `class Window : QMainWindow`, built from `(Config, Theme*, Bookmarks*, History*, Sites*, Downloads*,
  QWebEngineProfile*)`.
  - It has a toolbar, find bar, info bar (for permissions and certificates), a popup panel overlay, a DevTools dock,
    and a context menu.
  - `void open(const QUrl&)` loads in the one page.
  - `HomeScheme : QWebEngineUrlSchemeHandler` serves `orca://home`: an HTML page in the theme's colors, with a
    search form that posts to the search template and tiles for up to 24 bookmarks.

What the window must do:

- **Toolbar,** in this order:
  - back and forward, disabled when there is nowhere to go
  - reload, which turns into stop while loading
  - home
  - the address bar
  - the star, filled when the page is bookmarked
  - the bookmarks button, a menu of bookmarks with rename and delete for each, plus "Import from Chromium" when
    `~/.config/chromium/Default/Bookmarks` exists
  - the downloads button, a popover with each item's name, progress, and open / show in folder / cancel; it has a
    badge while downloads are active
  - the menu button, holding: allow ads on this site, clear history, private window note, zoom −/+/reset, print,
    and about
  - a 2 px progress line under the toolbar
- **Address bar:**
  - It shows the URL, and a lock or warning icon in front for https, http, or a certificate error.
  - A `QCompleter` over `History::suggest` and bookmarks shows 8 rows.
  - Enter goes through `Input::resolve`.
  - Esc restores the URL and gives the page back focus.
  - Focus selects all.
- **Context menu:** built in `contextMenuEvent` from `QWebEngineContextMenuRequest`, with the items in the spec
  and in that order. "Open" on a link loads it in place. "Inspect" opens the DevTools dock with its own page on
  the same profile.
- **Keys:** the full list in the spec's Builder's calls. The mouse back and forward buttons go back and forward.
- **Behavior:**
  - Zoom applies `Sites::zoom` on each load and saves on change.
  - Permission requests show the info bar, "<host> wants to use your camera — Allow / Block", with the answer saved
    in `Sites`. A saved answer is applied without asking.
  - Fullscreen requests are accepted and the window goes fullscreen. Esc leaves.
  - `Downloads::finished` sends `Notify::send("Downloaded", name)`.
  - Site notifications go through `profile->setNotificationPresenter` to `Notify::send`.
  - The window title is the page title, plus " — orca".
  - On close it saves the last URL to `~/.local/share/orca/last` (not in private mode).
- [ ] Step 1: build and run `build/orca https://example.com`.
  - Expected: the window shows, links work, and the right-click menu shows the page items.
  - A test page in `tests/pages/popup.html` with a `target=_blank` link, a middle-clickable link, a
    `window.open(url,'x','width=400,height=500')` button, and a download link loads the first two in place, opens
    the panel for the third, and the fourth saves to `~/Downloads` and sends a notification.
- [ ] Step 2: screenshot with `grim` and check the window against the theme.
- [ ] Step 3: `bin/test`. Expected: still passing.
- [ ] Step 4: commit "The window: toolbar, address bar, menus, downloads, bookmarks".

### Task 8: main: flags, profile, single instance

**Files:** Modify `src/main.cpp`. Create `src/instance.h/.cpp`. Test: `tests/tst_orca.cpp`.

**Interfaces:**
- Produces:
  - `class Instance : QObject`
    - `bool Instance::forward(const QString &name, const QStringList &args)` returns true when a running orca took
      the args, via `QLocalSocket` connecting to `name` with a 300 ms timeout.
    - `void listen(const QString &name)` emits `opened(QStringList)`.
  - `static QStringList Instance::chromiumFlags()` returns:
    - `--renderer-process-limit=1`
    - `--enable-features=VaapiVideoDecoder,VaapiVideoDecodeLinuxGL,AcceleratedVideoDecodeLinuxGL`
    - `--disable-features=BackForwardCache` (it keeps old pages alive in memory)
    - `--enable-gpu-rasterization`
- What `main` does:
  - It appends `chromiumFlags()` to `QTWEBENGINE_CHROMIUM_FLAGS` before `QApplication`.
  - It sets `setDesktopFileName("orca")`.
  - `--private` uses an off-the-record `QWebEngineProfile`. Otherwise it uses a named profile `orca` with its
    storage and cache paths set from Global Constraints and the HTTP cache capped at 200 MB.
  - The socket name is `orca-<uid>`, or `orca-private-<uid>` for private.
  - It installs the `Interceptor`, starts the `BlocklistUpdater`, and opens `argv` URLs, else `last`, else home.
  - A second launch forwards its URL and exits 0. The running window loads it in place and raises itself.
- [ ] Step 1: test `instance_forwards_args`: listen on a temp name, `forward` from the same process, and receive
  `opened` with the args. Also `forward` to a name with nobody listening returns false within 1 s.
- [ ] Step 2: run. Expected: it fails to build.
- [ ] Step 3: implement.
- [ ] Step 4: run. Expected: pass.
- [ ] Step 5: on the machine, check `chrome://gpu` in orca for "Video Decode: Hardware accelerated". Play a
  YouTube video and watch `intel_gpu_top`, or check that `vainfo` works and the CPU is lower. If a flag does
  nothing on Qt 6.11, drop it and ledger it.
- [ ] Step 6: commit "One running orca, light engine flags, persistent and private profiles".

### Task 8b: Passwords

**Files:** Create `src/vault.h/.cpp`, `src/passwords.h/.cpp`, `src/chromium.h/.cpp`, `src/forms.js` (in
`icons.qrc`). Modify `orca.pro` to add `CONFIG += link_pkgconfig`, `PKGCONFIG += libsecret-1 libcrypto`, and
`QT += sql webchannel`. Test: `tests/tst_orca.cpp`.

**Interfaces:**
- Produces:
  - `struct Login { QString origin, user, password; }`, where `origin` is `scheme://host[:port]`.
  - `class Vault`, an interface:
    - `virtual QList<Login> find(const QString &origin)`
    - `virtual QList<Login> all()`, whose passwords are empty
    - `virtual bool save(const Login&)`, which replaces the same origin and user
    - `virtual bool remove(const QString &origin, const QString &user)`
    - `virtual QString password(const QString &origin, const QString &user)`
  - `MemoryVault` is for tests. `KeyringVault` uses libsecret's sync API with a schema `org.orca.Password` and
    attributes `origin` and `user`. Its constructor takes a `QString tag` that tests set to an extra attribute, so
    test items never mix with real ones and are cleaned up.
  - `enum class Offer { None, Save, Update }` and `Offer Passwords::offerFor(Vault&, const Login&, bool never)`:
    - `None` when the password is empty, or when the same password is already saved
    - `Update` when the user is saved with another password
    - otherwise `Save`
    - `never` gives `None`
  - `Sites` gains `bool neverSave(host)` and `void setNeverSave(host, bool)`.
  - Chromium import:
    - `QByteArray Chromium::decrypt(const QByteArray &value, const QByteArray &safeStoragePassword)`:
      - `v11` takes the key `PBKDF2-HMAC-SHA1(password, "saltysalt", 1 iteration, 16 bytes)`.
      - `v10` uses the password `peanuts`.
      - Both use AES-128-CBC with an IV of 16 spaces and PKCS#7 padding, and give an empty result on failure.
    - `QList<Login> Chromium::readLogins(const QString &loginDataPath, const QByteArray &safeStorage)` copies the
      file to a temp path first (Chromium locks it), and reads `origin_url`, `username_value`, and
      `password_value` from `logins` where `blacklisted_by_user = 0`.
    - `QByteArray Chromium::safeStorage()` looks up libsecret schema `chrome_libsecret_os_crypt_password_v2` with
      attribute `application=chromium`, falls back to `chrome_libsecret_os_crypt_password_v1`, and is empty when
      neither is found.
  - `forms.js` is injected as a `QWebEngineScript` in `ApplicationWorld` at `DocumentReady` on all frames:
    - On a form submit, or a click or Enter on a form holding a visible `input[type=password]`, it sends
      `{origin, user, password}` over a `QWebChannel` object `orca`.
    - The user is the nearest preceding text or email input.
    - It exposes `fill(user, password)` to the C++ side.

- [ ] Step 1: tests:
  - `offer_cases` covers all four outcomes.
  - `memory_vault_replace_remove`.
  - `keyring_roundtrip`: save, find, password, all, and remove with a test tag. It is `QSKIP`ped when no Secret
    Service is on the session bus.
  - `chromium_decrypt_v11_v10` encrypts known text with OpenSSL in the test, then decrypts it. A wrong key gives
    an empty result.
  - `chromium_read_logins_fixture` creates a SQLite `logins` table in a temp dir, with one blacklisted row.
- [ ] Step 2: run. Expected: it fails to build.
- [ ] Step 3: implement, and wire up the window: the save bar, the key icon, the Passwords dialog, and "Import from
  Chromium" doing bookmarks plus passwords with a count of each in a notification.
- [ ] Step 4: run. Expected: pass.
  - Check by hand on a local test login form (`tests/pages/login.html`, which posts to itself): sign in, save,
    reload, and it fills.
  - Never print a real password in a log or tool output.
- [ ] Step 5: commit "Save, fill, and import passwords".

### Task 9: Package, default browser, measure

**Files:** Create `bin/install`, `bin/measure`, `pkgbuild/PKGBUILD`, `pkgbuild/orca.desktop`, `pkgbuild/orca.svg`.
Update `README.md`.

- **The desktop file:**
  - `Exec=orca %U`, `MimeType=text/html;application/xhtml+xml;x-scheme-handler/http;x-scheme-handler/https;`
  - `StartupWMClass=orca`, `Categories=Network;WebBrowser;`
  - an action "New private window" with `Exec=orca --private`
- **PKGBUILD:** depends on `qt6-base qt6-webengine qt6-svg qt6-wayland`.
- **`bin/install`:** runs `makepkg -fsi --noconfirm` in `pkgbuild/`, then sets the default browser with
  `env -u BROWSER XDG_CURRENT_DESKTOP= xdg-settings set default-web-browser orca.desktop`, as
  `omarchy-default-browser` does.
- **`bin/measure URL`:**
  - It starts orca, and Chromium with a fresh temp profile and the user's flags, one at a time, on the same URL.
  - It waits 20 s, then sums PSS from `/proc/<pid>/smaps_rollup` over the process and its children.
  - It also times the start to the window being mapped, by polling `hyprctl clients` for the class.
  - It prints a table.
- [ ] Step 1: `bin/install`. Expected: the package installs, `orca` is in the launcher, and
  `xdg-settings get default-web-browser` prints `orca.desktop`.
- [ ] Step 2: `bin/measure https://en.wikipedia.org/wiki/Orca` and one ad-heavy news site. Put the numbers in the
  README as measured, with the date.
- [ ] Step 3: add the repo to the git-backup lists (`~/.local/bin/git-backup` and the `system-config` copy), and
  commit system-config.
- [ ] Step 4: commit "Package orca and make it the default browser".

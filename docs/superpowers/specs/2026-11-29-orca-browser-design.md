# orca: a light single-window browser

## Intent

A modern web browser for this laptop (Celeron N4020, 2 cores, no AVX, 3.6 GB RAM, Omarchy on Hyprland) that can do
what a normal browser does, but holds one page at a time and stays light while it runs. Chromium is heavy here and
surf (WebKitGTK) feels slow. orca replaces both for everyday use.

What success looks like: it opens fast, scrolls and plays video smoothly, sites work as they do in Chromium, and it
uses clearly less memory than Chromium on the same page.

## Goals

- **One window, one page.** Links that ask for a new tab or window (middle-click, `target=_blank`, `window.open`)
  load in place (see Popups below for the one exception).
- **Chrome:** back, forward, reload (it turns into stop while a page loads), and home buttons, an address bar, a
  bookmark star, a bookmarks button, a downloads button, and a thin progress line.
- **Address bar:** takes a URL or a search (DuckDuckGo by default, can be changed in the config). It suggests
  matches from bookmarks and history as you type. It shows a lock for HTTPS and a warning for plain HTTP or a bad
  certificate.
- **Right-click menu,** built from what is under the pointer:
  - **page:** back, forward, reload, bookmark this page, save page, print, view source, inspect
  - **link:** open, copy link, download link
  - **image:** open image, copy image, save image, copy image address
  - **selected text:** copy, search the web for "…"
  - **text field:** undo, redo, cut, copy, paste, select all
- **Downloads:** saved straight to `~/Downloads` with a unique name. The downloads button shows each one's progress,
  with open, show in folder, and cancel. A desktop notification fires when one finishes.
- **Bookmarks:** the star adds or removes the current page. The bookmarks button lists them, and each can be renamed
  or deleted. They are stored in a plain JSON file, and there is a one-time import from Chromium's bookmarks.
- **Passwords** (added at the user's request mid-build: "have it fill and save passwords and import chromium
  too"):
  - **Saving:** after you sign in on a page, a slim bar asks "Save password for <user> on <site>? Save / Never for
    this site". If that user is already saved with a different password, it asks to update instead.
  - **Storage:** passwords are kept in the system keyring (GNOME Keyring, through libsecret), never in orca's own
    files.
  - **Filling:** with one saved login for the site, orca fills the form when the page loads. With more than one,
    a key icon in the address bar lists the usernames, and picking one fills it.
  - **Managing:** "Passwords" in the menu lists saved logins (site, user), with copy password and delete.
  - **Import from Chromium:** one menu item imports bookmarks and passwords. Passwords are read from Chromium's
    `Login Data`, decrypted with its "Chromium Safe Storage" key from the same keyring.
  - **How it works:** the form-watching script runs in an isolated world, so page scripts cannot see it or the
    passwords it fills.
- **History:** kept for address-bar suggestions, with "clear history" in the menu.
- **The rest of a modern browser:**
  - find in page (Ctrl+F)
  - zoom, remembered for each site
  - fullscreen video, and F11
  - site permission prompts in a slim bar (camera, microphone, location, notifications, screen share), each answer
    remembered for that site
  - site notifications sent to the desktop
  - the built-in PDF viewer
  - printing
  - logins that last (a persistent profile)
  - `--private` for a session that keeps nothing
- **Light by design:**
  - an ad and tracker blocker, which blocks requests to listed domains
  - hardware video decoding on the Intel GPU (VA-API)
  - the engine limited to one page process
  - a capped disk cache
  - nothing left running after the window closes
- **Looks like Omarchy:** chrome colors come from the current theme's `colors.toml`, and the window follows a theme
  change while open. Pages get the theme's light or dark preference.
- **A real desktop app:**
  - an `orca` command and a launcher entry
  - set as the default browser
  - a link clicked in another app goes to the running orca and replaces its page, so it never starts a second copy

## Non-goals

- Tabs, a second window, split views.
- Sync, accounts, autofill of addresses and cards.
- Browser extensions.
- Cosmetic ad filtering (hiding page elements). orca only blocks requests.
- Widevine DRM (Netflix and similar). This may not work, and orca will not chase it.

## Anti-goals

These would make it a failure even if it works:

- startup or memory that drifts toward Chromium's
- background processes, update checkers, or telemetry
- prompts or dialogs for things that can be quiet: downloads just go to `~/Downloads`

## Constraints

- **Engine:** Qt WebEngine 6.11.2 (Chromium 140), on Qt 6.12 base. A test program built and ran here.
- **Code:** C++ with Qt Widgets. Builds with `qmake6` and `make`. There is no cmake on the machine, and none is
  needed.
- **Platform:** Wayland-native under Hyprland.
- **Files follow XDG:**
  - `~/.config/orca/config.json` for settings
  - `~/.local/share/orca/` for the profile, bookmarks, history, and per-site settings
  - `~/.cache/orca/` for the cache and blocklist
- **Repo:** `/run/media/d/SD128/orca`. Private on GitHub once the old `samruger/orca` repo is gone, and added to
  the nightly git backup.

## Approaches

1. **C++ with Qt Widgets and Qt WebEngine (picked).** Native widgets for the bar and buttons, with the page filling
   the rest. This is the thinnest layer around the engine, and the right-click menu is Qt's own, which can be
   trimmed.
2. **C++ with Qt Quick and Qt WebEngine.** This is how Omarchy's own apps are made. It was dropped because the page
   is drawn through an extra scene-graph layer, which costs GPU and memory on every frame you scroll.
3. **Python with PyQt.** It was dropped because it adds 30–50 MB and a slower start, and it needs extra packages.

## Decided

- **One page at a time.** A new-tab or new-window link replaces the page. The user's words: "a second window would
  be double the resources as im sure a tab is".
- **Engine and toolkit:** Qt WebEngine with Qt Widgets in C++ (option 1).
- **Built in:** the blocker, VA-API, the one-page-process limit, theme colors, and default browser. The user said
  "go with your calls".

## Builder's calls

These were made on the user's behalf and can be changed:

- **Popups:**
  - Ordinary new-tab and new-window links replace the page.
  - The exception is a page script opening a popup it needs to talk back to, which is how most "Sign in with
    Google/Apple/…" windows work. That opens in a temporary panel over the page, inside the same window, and closes
    itself when the sign-in finishes.
  - Replacing the page there would break those sign-ins. The panel costs a second page process only while it is
    open.
- **Start:** orca reopens the last page. Home is a small built-in page with a search box and bookmark tiles.
- **Blocklist:** a hosts-style domain list (StevenBlack unified hosts), fetched on first run and refreshed weekly.
  Domains and their subdomains are matched with a hash set. The menu has "allow on this site" for a site that breaks.
- **Keys:**

  | Key | Action |
  |---|---|
  | Ctrl+L | focus the address bar |
  | Ctrl+R / F5 | reload |
  | Esc | stop |
  | Alt+←/→ and the mouse's side buttons | back / forward |
  | Alt+Home | home |
  | Ctrl+D | bookmark |
  | Ctrl+B | bookmarks |
  | Ctrl+J | downloads |
  | Ctrl+F | find |
  | Ctrl+± / Ctrl+0 | zoom |
  | F11 | fullscreen |
  | F12 | inspect |
  | Ctrl+P | print |
  | Ctrl+Q | quit |

- **Inspect** opens DevTools docked at the bottom of the same window, only when asked.
- **Packaging:** a PKGBUILD so it installs as an Arch package and shows in the launcher, as Omarchy apps do.
- **Tests:**
  - Qt Test units for the parts with logic: address-bar input to URL or search, blocklist matching, the bookmark
    and history stores, download file naming, per-site settings, config loading, and theme parsing.
  - An offscreen smoke test that loads a local page.
  - A measured comparison against Chromium for memory and startup.

## Left to the builder

- Exact Chromium flags for VA-API and the process limit on this Qt version, verified on the machine.
- Icons: a symbolic icon set drawn in the theme's foreground color.
- The layout details of the downloads and bookmarks popovers.

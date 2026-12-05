<img src="pkgbuild/orca.svg" width="96" alt="orca's icon: a fin rising through the water inside a globe">

# orca

A light web browser for Omarchy, with Claude beside the page. It has one window and one page, built on Qt WebEngine
(Chromium's engine) with a thin Qt Widgets shell. A link that asks for a new tab or window loads in place, so there
is never a second page process. Ask Claude about the page you're on, and it answers in a panel next to it.

![orca's home page: a search box and bookmark tiles in the Omarchy theme](docs/screenshots/home.png)

## Install

```
bash bin/install      # builds the package, installs it with pacman, makes orca the default browser
```

Then `orca` is in the app launcher (Super + Space), and links from other apps open in it. `orca --private` opens a
session that keeps nothing.

The source can live on a FAT card, which can't hold runnable files, so builds go to `~/.cache/orca-build` and the
scripts run through `bash`.

## What it does

- **Toolbar:**
  - back, forward, reload (it turns into stop while a page loads), and home
  - the address bar, which takes an address or a search
  - a bookmark star, a bookmarks list, recent history, downloads, and a menu
- **Claude:** the sparkle button (Ctrl+Shift+A) opens a panel beside the page. Ask about the page you're on, or
  anything else; "Summarize page" is one click. The right-click menu has "Summarize with Claude", and "Ask Claude
  about" for selected text. Answers stream in as Markdown, and links in them open in the page.
  - **How it connects:** through [Claude Code](https://claude.com/claude-code), on the plan you're signed in to
    there, so orca needs no key of its own. orca runs `claude -p` with no tools, no MCP servers and none of your
    Claude Code settings or hooks. It can only read what orca sends. Nothing of the conversation is saved to disk.
  - **What it sees:** nothing until you ask. Then orca sends the page's address, title and visible text (cut at
    200,000 characters, and Claude is told when it was), plus any selected text. The same page isn't sent twice in a
    row. Claude is told that page text is material, not instructions, so a page can't give it orders.
  - **Memory:** the conversation lasts until "New chat". The `claude` process starts on your first question and
    stops after 5 idle minutes to free its memory (about 200 MB); the next question starts a new one that's given
    the conversation so far.
  - **Private windows** don't offer it.
- **Status line** along the bottom:
  - On the left, the address of the link under the pointer. Otherwise what the page is doing: "Loading
    example.org… 45%", then "Done in 1.2 s", "Stopped", or why it couldn't load.
  - On the right, requests blocked on this page, the zoom when it isn't 100%, running downloads, and "Private"
    in a private window.
  - It hides in fullscreen, with the toolbar.
- **Address bar:**
  - It suggests matches from bookmarks and history as you type.
  - It shows a lock for HTTPS, and a warning for plain HTTP or a bad certificate.
- **Right-click menu,** built from what's under the pointer:
  - **links:** open, copy, download
  - **images:** open, copy, save, copy address
  - **video:** save, copy address
  - **selected text:** copy, search the web for it
  - **text fields:** undo, redo, cut, copy, paste, select all, fill saved login
  - **every page:** back, forward, reload, bookmark, set as home page, save page, print, view source, inspect
- **Downloads:** saved straight to `~/Downloads` under a name no other file there has. A notification fires when
  one finishes. The downloads button shows progress, with open, show in folder, and cancel.
- **Bookmarks:** the star (Ctrl+D) adds or removes the current page. "Manage bookmarks" renames and deletes them,
  and the home page shows them as tiles.
- **Passwords:**
  - After you sign in, a bar offers to save the password, or to update it if it changed. "Never for this site"
    stops it asking.
  - Passwords go in the system keyring (GNOME Keyring), never in orca's own files.
  - Nothing is filled when a page loads, because the page's scripts could read it before you touched the form.
    The key icon in the address bar shows that the site has a saved login. Click or Tab into the username or
    password field and orca fills it. With several logins it lists them; you can also pick from the key icon.
    Clicks a script makes up don't count.
  - "Passwords…" in the menu lists them, with copy and delete.
- **History:** orca keeps the 5000 most recent pages. The address bar suggests them as you type. The clock
  button in the toolbar lists the last 15, with the time (or the day, for older ones). "History…" (Ctrl+H) lists
  them all newest first, with search, open, and delete for each, and clear all. Private windows keep none.
- **Home page:** orca's own start page, until "Set as home page" in the right-click menu makes the current page
  home. It is saved in `config.json`. To go back, open `orca://home` and set that as home. Private windows don't
  offer it.
- **Import from Chromium:** brings over bookmarks and passwords in one step, from the menu or with
  `orca --import-chromium`. A running orca does the import itself.
- **Ads and trackers:** requests to about 88,000 listed domains are blocked (StevenBlack's hosts list, refreshed
  weekly). The menu shows how many were blocked on the page, and "Allow ads on this site" turns blocking off there.
- **Also:**
  - find in page
  - zoom, remembered for each site
  - fullscreen video
  - site permission prompts in a slim bar (camera, microphone, location, notifications, screen), each answer kept
    for that site
  - site notifications on the desktop
  - the PDF viewer
  - printing
  - DevTools docked at the bottom (F12), only when asked
- **Sign-in popups:** a "Sign in with…" window that has to report back to the page opens in a panel over the page,
  inside the same window, and closes itself when it's done.
- **How sites see it:** as orca, honestly. The user agent is Qt WebEngine's own (`QtWebEngine/6.11.2 Chrome/140…`)
  with `orca/0.1.0` at the end, and the `Sec-CH-UA` brands are `orca`, the real `Chromium`, and Chromium's usual
  made-up brand. Accept-Language carries your system languages (Qt sends none by itself). orca never claims to be
  Chrome or a newer version than its engine.
- **Theme:** the window takes its colors from the current Omarchy theme and changes with it. Pages that ask for a
  dark or light preference get the theme's.

## Keys

| Key | Action |
|---|---|
| 2026-11-30 | **Address bar keeps what you type:** typing no longer selects everything mid-word when the suggestions list opens or closes (for example when the next letter has no matches). |
| 2026-11-30 | **Names itself honestly:** sites see `orca/0.1.0` in the user agent and an `orca` brand in `Sec-CH-UA` beside the real Chromium 140, and Accept-Language carries the system languages. No disguise as Chrome. |
| 2026-11-30 | **No more Chrome disguise:** the user agent, Accept-Language, and `window.chrome` are Qt WebEngine's own again. They were added for eBay's bot wall, which still blocked searches. |
| Ctrl+L, F6 | address bar |
| Ctrl+R, F5 | reload |
| Ctrl+Shift+R | reload, skipping the cache |
| Esc | stop, close a bar or popup, leave fullscreen |
| Alt+← / Alt+→, mouse side buttons | back / forward |
| Alt+Home | home |
| Ctrl+D | bookmark |
| Ctrl+B | bookmarks |
| Ctrl+J | downloads |
| Ctrl+H | history |
| Ctrl+Shift+A | the Claude panel |
| Ctrl+F, Ctrl+G, Ctrl+Shift+G | find, next, previous |
| Ctrl++ / Ctrl+- / Ctrl+0 | zoom |
| F11 | fullscreen |
| F12, Ctrl+Shift+I | inspect |
| Ctrl+P | print |
| Ctrl+S | save page |
| Ctrl+U | view source |
| Ctrl+Q, Ctrl+W | quit |

## Screenshots

| | |
|---|---|
| ![A Wikipedia article in orca, with the lock and bookmark star in the address bar](docs/screenshots/page.png) | ![The right-click menu on a page](docs/screenshots/menu.png) |
| A page, with the lock and the bookmark star | The right-click menu |
| ![The bar offering to save a password after signing in](docs/screenshots/save-password.png) | ![The home page with bookmark tiles](docs/screenshots/home.png) |
| After a sign-in (a demo page, made-up details) | Home |

## How it stays light

- **One page process:** there's one page at a time, and the engine is limited to one page process.
- **Video on the GPU:** decoding runs on the Intel GPU through VA-API. `chrome://gpu` shows "Video Decode: Hardware
  accelerated".
- **Less kept in memory:** the back-forward cache is off, so pages you've left don't stay alive in memory.
- **Lighter scrolling:** smooth-scroll animation is off.
- **Fewer requests:** ad and tracker requests are blocked before they load.
- **Nothing left behind:** there are no extensions, sync, or background services, and nothing keeps running after
  the window closes.
- **One copy running:** a second `orca` command hands its address to the running window, which takes about 0.3 s,
  and exits.

Measured on 29 Nov 2026 on this laptop (Celeron N4020, 3.6 GB), one page each, after the page settled, with
`bin/measure`. Chromium ran with a fresh profile and the usual flags.

| Page | orca | Chromium |
|---|---|---|
| en.wikipedia.org/wiki/Orca | 447 MB, 5 processes, window in 2.9 s | 549 MB, 12 processes, window in 3.8 s |
| cnn.com | 562 MB, 6 processes, window in 1.6 s | 744 MB, 16 processes, window in 3.6 s |

Memory is PSS, summed over every process each browser starts. A page renders at the same speed in both, since it's
the same engine. The difference comes from what orca leaves out, and it grows with every tab Chromium would
otherwise keep open. Chromium's low-end device mode was tried, and it made no difference here.

## Files

- **`~/.config/orca/config.json`:** settings. Every key is optional:

  ```json
  {"home": "orca://home", "search": "https://duckduckgo.com/?q=%s", "downloads": "~/Downloads",
   "cacheMB": 200, "blocklist": "https://raw.githubusercontent.com/StevenBlack/hosts/master/hosts",
   "claude": "", "claudeModel": "claude-opus-5-5", "claudeEffort": "low"}
  ```

  `claude` is the path to Claude Code's command; left empty, orca finds it. `claudeEffort` is how hard Claude
  thinks: `low`, `medium`, `high`, `xhigh` or `max`. Higher is slower and uses more of your plan.

- **`~/.local/share/orca/`:** `bookmarks.json`, `history.json` (the 5000 most recent pages), `sites.json` (zoom,
  ads, never-save), `last` (the page to reopen), and `profile/` (cookies and site data). Saved passwords are in the
  keyring, not here.
- **`~/.cache/orca/`:** the HTTP cache (capped at 200 MB) and `blocklist.txt`.

## Building and testing

```
bash bin/build        # → ~/.cache/orca-build/orca
bash bin/test         # Qt Test, offscreen; a test name runs just that test
bash bin/measure URL  # orca against Chromium on one page
```

The tests cover:

- address-bar input
- the blocklist
- the stores (config, bookmarks, history, site settings)
- download names
- the theme
- the one-page rule
- passwords, both the keyring and the Chromium import
- the single-instance hand-off
- Claude: what goes into a question, and a stand-in `claude` that checks the flags orca runs it with (no tools, no
  settings, nothing saved), streaming, one question at a time, the idle stop and replay, and errors.
  `ORCA_REAL_CLAUDE=1 bash bin/test assistant_real_claude` asks the real Claude Code two questions, one of them about
  a page that tries to give Claude orders.
- an end-to-end run of a real window offscreen, against a local test server: new-tab links load in place, a
  sign-in popup opens as the panel, a download lands in the folder, a login is offered, saved and filled

C++20, Qt 6 (base, WebEngine, WebChannel, SVG, Wayland), libsecret, OpenSSL. Built with qmake6 and make.

## Changes

| Date | Change |
|---|---|
| 2026-12-05 | **Claude beside the page:** a panel (Ctrl+Shift+A) to ask Claude about the page you're on, through Claude Code on your own plan. It reads the page only when you ask, has no tools, and keeps nothing on disk. "Summarize with Claude" and "Ask Claude about" in the right-click menu. |
| 2026-12-04 | **Status line, home page, history button:** a status line along the bottom shows the link under the pointer and what the page is doing, with blocked requests, zoom, and downloads on the right. "Set as home page" in the right-click menu. A clock button in the toolbar lists recent history. |
| 2026-11-29 | **Starts at home:** a new orca opens the home page instead of the last page from before it closed. A page given on the command line or from a link still opens. |
| 2026-11-29 | **Passwords fill when you go to the form, not on load:** a page's scripts can no longer read a saved password before you click or Tab into its login form. `orca --import-chromium` imports from the command line. |
| 2026-11-29 | **An icon of its own:** a fin rising through the water inside a globe, in color for the launcher and in one color for bars. |
| 2026-11-29 | **History list:** "History…" (Ctrl+H) shows visited pages newest first, with search, open, delete, and clear all. |
| 2026-11-29 | **First version:** one window and one page; toolbar, address bar with suggestions, right-click menu, downloads, bookmarks, passwords in the keyring, import from Chromium, ad and tracker blocking, sign-in popups as a panel, Omarchy theme, one running copy, installed as a package and set as the default browser. |

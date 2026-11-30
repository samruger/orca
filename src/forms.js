// orca's sign-in helper. It runs in an isolated world: the page's own scripts cannot see it, call it, or read
// what it fills. It tells orca when a form with a password is sent, and fills one when orca asks.
(function () {
  if (window.__orcaForms) return;
  window.__orcaForms = true;
  let bridge = null, sent = "";
  // Once connected, say so: orca fills a saved login then, which is never too early for this page.
  new QWebChannel(qt.webChannelTransport, ch => {
    bridge = ch.objects.orca;
    if (window === window.top) bridge.ready(location.origin);
  });

  const visible = el => !!(el && el.offsetParent !== null && !el.disabled && el.type !== "hidden");
  const passwords = root => [...(root || document).querySelectorAll("input[type=password]")].filter(visible);
  // The username is the closest text-like field before the password: email, text, tel, or one marked username.
  function userFor(pw) {
    const all = [...document.querySelectorAll("input")].filter(visible);
    const at = all.indexOf(pw);
    for (let i = at - 1; i >= 0; i--) {
      const t = (all[i].type || "text").toLowerCase();
      if (["email", "text", "tel"].includes(t) || all[i].autocomplete === "username") return all[i];
    }
    return null;
  }
  function report(scope) {
    const pw = passwords(scope).find(p => p.value);
    if (!pw || !bridge) return;
    const u = userFor(pw), user = u ? u.value.trim() : "";
    const key = user + "\u0000" + pw.value;
    if (key === sent) return;
    sent = key;
    bridge.submitted(location.origin, user, pw.value);
  }
  document.addEventListener("submit", e => report(e.target), true);
  // Many sign-ins never submit a form: they post from a button's click, or on Enter in the password field.
  document.addEventListener("click", e => {
    const b = e.target.closest && e.target.closest("button, input[type=submit], input[type=button], [role=button]");
    if (b) report(b.form || null);
  }, true);
  document.addEventListener("keydown", e => {
    if (e.key === "Enter" && e.target && e.target.type === "password") report(e.target.form || null);
  }, true);

  // Set a value the way typing would, so pages built on frameworks that watch input events notice it.
  function put(el, value) {
    const set = Object.getOwnPropertyDescriptor(HTMLInputElement.prototype, "value").set;
    set.call(el, value);
    el.dispatchEvent(new Event("input", { bubbles: true }));
    el.dispatchEvent(new Event("change", { bubbles: true }));
  }
  window.__orcaFill = function (user, password) {
    const pw = passwords()[0];
    if (!pw) return false;
    const u = userFor(pw);
    if (u && user && !u.value) put(u, user);
    put(pw, password);
    sent = (user || "") + "\u0000" + password;     // filling is not a new sign-in to offer to save
    return true;
  };
})();

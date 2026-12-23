(function(){
  if (window.__acds) return;
  var D = document, refN = 0, MAXEL = 70;
  var refs = {};                                   /* ref number -> element (also works inside shadow roots and same-origin frames) */
  var SEL = 'a[href],button,input,select,textarea,summary,[role=button],[role=link],[role=tab],[role=checkbox],[role=radio],[role=switch],[role=menuitem],[role=menuitemcheckbox],[role=menuitemradio],[role=option],[role=searchbox],[role=combobox],[role=textbox],[onclick],[contenteditable=""],[contenteditable=true],[tabindex]:not([tabindex="-1"])';
  function vis(el) {
    try {
      var r = el.getBoundingClientRect();
      if (r.width <= 0 || r.height <= 0) return false;
      var w = el.ownerDocument.defaultView || window;
      var s = w.getComputedStyle(el);
      return s.visibility !== 'hidden' && s.display !== 'none' && s.opacity !== '0';
    } catch (e) { return false; }
  }
  function clip(s, n) { s = String(s == null ? '' : s).replace(/\s+/g, ' ').trim(); return s.length > n ? s.slice(0, n - 1) + '…' : s; }
  function labelText(l) { try { var c = l.cloneNode(true); [].forEach.call(c.querySelectorAll('select,input,textarea,button,script,style'), function (x) { x.remove(); }); return c.textContent || l.innerText || ''; } catch (e) { return l.innerText || ''; } }
  function labelOf(el) {
    var t = el.getAttribute('aria-label') || '';
    if (!t) { var lb = el.getAttribute('aria-labelledby'); if (lb) { var le = el.ownerDocument.getElementById(lb.split(/\s+/)[0]); if (le) t = le.innerText || le.textContent || ''; } }
    if (!t && el.labels && el.labels.length) t = labelText(el.labels[0]);
    if (!t) t = el.getAttribute('placeholder') || '';
    if (!t) t = el.getAttribute('title') || '';
    var tag = el.tagName.toLowerCase();
    if (!t && (tag === 'button' || tag === 'a' || tag === 'summary' || el.getAttribute('role') || el.getAttribute('onclick') || el.hasAttribute('tabindex'))) t = el.innerText || el.textContent || '';
    if (!t && tag === 'input' && /^(button|submit|reset)$/i.test(el.type)) t = el.value;
    if (!t && tag === 'input' && el.type === 'image') t = el.alt || '';
    if (!t && (tag === 'a' || tag === 'button')) { var im = el.querySelector('img[alt]'); if (im) t = im.alt; if (!t) { var sv = el.querySelector('svg title'); if (sv) t = sv.textContent; } }
    if (!t) t = el.getAttribute('name') || el.id || '';
    if (!t && tag === 'a') { try { var u = new URL(el.href); t = u.hostname + u.pathname; } catch (e) {} }
    return clip(t, 90);
  }
  function refOf(el) {
    var r = el.getAttribute('data-acds-ref');
    if (!r || refs[r] !== el) { r = String(++refN); try { el.setAttribute('data-acds-ref', r); } catch (e) {} }
    refs[r] = el;
    return +r;
  }
  function byRef(n) {
    var el = refs[String(+n)];
    if (el && el.isConnected) return el;
    return D.querySelector('[data-acds-ref="' + String(+n) + '"]');
  }
  function kind(el) {
    var tag = el.tagName.toLowerCase(), role = el.getAttribute('role');
    if (tag === 'a') return 'link';
    if (tag === 'button' || role === 'button' || tag === 'summary') return 'button';
    if (tag === 'select') return 'select';
    if (tag === 'textarea') return 'textarea';
    if (tag === 'input') {
      var ty = (el.type || 'text').toLowerCase();
      if (ty === 'submit' || ty === 'button' || ty === 'reset' || ty === 'image') return 'button';
      if (ty === 'checkbox' || ty === 'radio') return ty;
      return 'input:' + ty;
    }
    if (role === 'searchbox' || role === 'combobox' || role === 'textbox') return 'input:' + (role === 'searchbox' ? 'search' : 'text');
    if (el.isContentEditable) return 'textarea';
    return role || 'element';
  }
  function isTextField(el) {
    var t = el.tagName;
    if (t === 'TEXTAREA') return true;
    if (t === 'INPUT') return !/^(password|hidden|file|checkbox|radio|submit|button|reset|image|range|color)$/i.test(el.type || 'text');
    return !!el.isContentEditable || /^(searchbox|textbox|combobox)$/.test(el.getAttribute('role') || '');
  }
  /* every document root we can reach: the page, open shadow roots, same-origin frames */
  function roots() {
    var out = [], seen = [];
    function walk(root, depth) {
      if (seen.indexOf(root) >= 0 || depth > 6) return;
      seen.push(root); out.push(root);
      var kids = [];
      try { kids = root.querySelectorAll('*'); } catch (e) {}
      for (var i = 0; i < kids.length && i < 6000; i++) {
        var k = kids[i];
        if (k.shadowRoot) walk(k.shadowRoot, depth + 1);
        else if (k.tagName === 'IFRAME' || k.tagName === 'FRAME') { try { if (k.contentDocument && vis(k)) walk(k.contentDocument, depth + 1); } catch (e) {} }
      }
    }
    walk(D, 0);
    return out;
  }
  function inView(el) {
    try { var r = el.getBoundingClientRect(), vh = window.innerHeight || 800, vw = window.innerWidth || 1200; return r.bottom > 0 && r.top < vh && r.right > 0 && r.left < vw; } catch (e) { return false; }
  }
  /* visible interactive elements, those on screen first (in reading order), then the rest */
  function collect(selector) {
    var list = [], rs = roots();
    for (var j = 0; j < rs.length; j++) {
      var all; try { all = rs[j].querySelectorAll(selector || SEL); } catch (e) { continue; }
      for (var i = 0; i < all.length; i++) {
        var el = all[i];
        if (el.tagName === 'INPUT' && el.type === 'hidden') continue;
        if (el.disabled || el.getAttribute('aria-hidden') === 'true' && !isTextField(el)) continue;
        if (!vis(el)) continue;
        list.push(el);
      }
    }
    var on = [], off = [];
    list.forEach(function (el) { (inView(el) ? on : off).push(el); });
    on.sort(function (a, b) {
      var ra = a.getBoundingClientRect(), rb = b.getBoundingClientRect();
      var dy = Math.round(ra.top / 24) - Math.round(rb.top / 24);
      return dy || (ra.left - rb.left);
    });
    return on.concat(off);
  }
  function read(maxChars) {
    var out = { url: location.href, title: D.title || '', elements: [], total: 0, password_fields: 0 };
    var txt = D.body ? (D.body.innerText || '') : '';
    out.text = clip(txt, Math.max(200, Math.min(maxChars || 3000, 20000)));
    var list = collect(), n = 0, seenKey = {};
    for (var i = 0; i < list.length; i++) {
      var el = list[i];
      out.total++;
      if (el.tagName === 'INPUT' && el.type === 'password') out.password_fields++;
      if (n >= MAXEL) continue;
      var k = kind(el), l = labelOf(el);
      var dk = k + '|' + l + '|' + (el.tagName === 'A' ? el.href : '');
      if (seenKey[dk]) { out.total--; continue; }            /* the same link twice (thumbnail + title) is listed once */
      seenKey[dk] = 1;
      var o = { r: refOf(el), k: k, l: l };
      if (el.tagName === 'A') { try { o.h = clip(el.href, 90); } catch (e) {} }
      if (/^input:/.test(k) && k !== 'input:password' && el.value) o.v = clip(el.value, 60);
      if (k === 'textarea' && el.value) o.v = clip(el.value, 60);
      if (k === 'select') o.v = clip(el.options && el.selectedIndex >= 0 ? el.options[el.selectedIndex].text : '', 40);
      if ((k === 'checkbox' || k === 'radio')) o.c = !!el.checked;
      out.elements.push(o); n++;
    }
    out.scroll = { y: Math.round(window.scrollY), h: Math.round(D.documentElement.scrollHeight), vh: Math.round(window.innerHeight) };
    return out;
  }
  function setVal(el, v) {
    var proto = el.tagName === 'TEXTAREA' ? HTMLTextAreaElement.prototype : HTMLInputElement.prototype;
    var d = Object.getOwnPropertyDescriptor(proto, 'value');
    if (d && d.set) d.set.call(el, v); else el.value = v;
    el.dispatchEvent(new Event('input', { bubbles: true }));
    el.dispatchEvent(new Event('change', { bubbles: true }));
  }
  /* returns true when the page did NOT handle the key (so a fallback is worthwhile) */
  function pressEnter(el) {
    var unhandled = true;
    ['keydown', 'keypress', 'keyup'].forEach(function (t) {
      var ok = el.dispatchEvent(new KeyboardEvent(t, { key: 'Enter', code: 'Enter', keyCode: 13, which: 13, bubbles: true, cancelable: true }));
      if (t === 'keydown' && !ok) unhandled = false;
    });
    return unhandled;
  }
  function submitOf(el) {
    var f = el.form || el.closest('form');
    if (f) { try { if (f.requestSubmit) f.requestSubmit(); else f.submit(); return true; } catch (e) {} }
    return false;
  }
  /* a click the way a person makes it: pointer + mouse sequence, then the click */
  function realClick(el) {
    try { el.scrollIntoView({ block: 'center', inline: 'center' }); } catch (e) {}
    var covered = '';
    try {
      var r = el.getBoundingClientRect(), x = Math.round(r.left + r.width / 2), y = Math.round(r.top + r.height / 2);
      var top = el.ownerDocument.elementFromPoint(x, y);
      if (top && top !== el && !el.contains(top) && !top.contains(el)) covered = ' (note: another element, "' + clip(top.getAttribute('aria-label') || top.innerText || top.tagName, 30) + '", is drawn over it; if nothing happened, close that first)';
      var o = { bubbles: true, cancelable: true, composed: true, clientX: x, clientY: y, button: 0, view: el.ownerDocument.defaultView };
      try { el.focus({ preventScroll: true }); } catch (e) {}
      if (window.PointerEvent) el.dispatchEvent(new PointerEvent('pointerdown', o));
      el.dispatchEvent(new MouseEvent('mousedown', o));
      if (window.PointerEvent) el.dispatchEvent(new PointerEvent('pointerup', o));
      el.dispatchEvent(new MouseEvent('mouseup', o));
    } catch (e) {}
    el.click();
    return covered;
  }
  function describe(el) { return kind(el) + ' "' + labelOf(el) + '"' + (el.tagName === 'A' && el.href ? ' -> ' + clip(el.href, 80) : ''); }
  function click(n) {
    var el = byRef(n);
    if (!el) return { ok: false, err: 'no element with ref ' + n + ' (read the page again: refs change after navigation)' };
    if (!vis(el)) return { ok: false, err: 'element ' + n + ' is not visible' };
    var what = describe(el);
    var note = realClick(el);
    if (el.type === 'checkbox' || el.type === 'radio') what += ' is now ' + (el.checked ? 'checked' : 'unchecked');
    return { ok: true, what: 'clicked ' + what + note };
  }
  /* the best "go" button for a field's form: visible submit control, preferring Search/Go/Find over "I'm feeling lucky" */
  function submitButton(scope) {
    if (!scope) return null;
    var bs = scope.querySelectorAll('button[type=submit],input[type=submit],input[type=image],button:not([type]),[role=button][aria-label*=earch i],button[aria-label*=earch i]');
    var best = null, bs_ = -9;
    for (var i = 0; i < bs.length; i++) {
      var b = bs[i];
      if (b.disabled || !vis(b)) continue;
      var s = (labelOf(b) + ' ' + (b.id || '') + ' ' + (b.name || '')).toLowerCase(), v = 0;
      if (/search|find|go\b|submit|send|sign|continue|next|ok\b|apply|post|add/.test(s)) v += 3;
      if (b.type === 'submit') v += 2;
      if (/lucky|reset|cancel|clear|close|voice|mic|image|lens/.test(s)) v -= 6;
      if (v > bs_) { bs_ = v; best = b; }
    }
    return bs_ > -3 ? best : null;
  }
  /* press "go" for a field: click the real button, else Enter, else submit the form (never both) */
  function go(el) {
    var f = el.form || (el.closest && el.closest('form'));
    var scope = f || (el.closest && el.closest('[role=search],header,nav,div'));
    var btn = f ? submitButton(f) : (el.closest && el.closest('[role=search]') ? submitButton(el.closest('[role=search]')) : null);
    if (btn) { realClick(btn); return 'clicked "' + labelOf(btn) + '"'; }
    var unhandled = pressEnter(el);
    if (unhandled && f) { if (submitOf(el)) return 'submitted the form'; }
    return 'pressed Enter';
  }
  function typeInto(el, text) {
    if (el.tagName === 'INPUT' || el.tagName === 'TEXTAREA') {
      el.focus(); try { el.select && el.select(); } catch (e) {}
      setVal(el, String(text));
    } else if (el.isContentEditable) {
      el.focus(); try { D.execCommand('selectAll'); D.execCommand('insertText', false, String(text)); } catch (e) { el.textContent = String(text); }
    } else if (/^(searchbox|textbox|combobox)$/.test(el.getAttribute('role') || '')) {
      el.focus(); el.textContent = String(text); el.dispatchEvent(new Event('input', { bubbles: true }));
    } else return false;
    return true;
  }
  function type(n, text, submit) {
    var el = byRef(n);
    if (!el) return { ok: false, err: 'no element with ref ' + n };
    var tag = el.tagName;
    if (tag === 'INPUT' && /^(password|hidden|file)$/i.test(el.type)) return { ok: false, err: 'refused: password, hidden and file fields cannot be typed into by the assistant (use the login tool for passwords)' };
    if (!vis(el)) return { ok: false, err: 'element ' + n + ' is not visible' };
    if (!isTextField(el)) return { ok: false, err: 'element ' + n + ' is not a text field' };
    if (!typeInto(el, text)) return { ok: false, err: 'element ' + n + ' is not a text field' };
    var how = submit ? go(el) : '';
    return { ok: true, what: 'typed into "' + labelOf(el) + '"' + (submit ? ' and ' + how : '') };
  }
  function select(n, v) {
    var el = byRef(n);
    if (!el || el.tagName !== 'SELECT') return { ok: false, err: 'ref ' + n + ' is not a select box' };
    return selectIn(el, v);
  }
  function selectIn(el, v) {
    v = String(v).toLowerCase().trim();
    var hit = -1, i, o;
    for (i = 0; i < el.options.length && hit < 0; i++) { o = el.options[i]; if (o.value.toLowerCase() === v || o.text.trim().toLowerCase() === v) hit = i; }
    for (i = 0; i < el.options.length && hit < 0; i++) { o = el.options[i]; if (o.text.trim().toLowerCase().indexOf(v) >= 0) hit = i; }
    if (hit < 0) return { ok: false, err: 'no option "' + v + '"; options are: ' + [].slice.call(el.options, 0, 12).map(function (x) { return x.text.trim(); }).join(' | ') };
    el.selectedIndex = hit; el.dispatchEvent(new Event('input', { bubbles: true })); el.dispatchEvent(new Event('change', { bubbles: true }));
    return { ok: true, what: 'selected "' + el.options[hit].text.trim() + '"' };
  }
  function scroll(dir) {
    var vh = window.innerHeight, y0 = window.scrollY;
    if (dir === 'top') window.scrollTo(0, 0);
    else if (dir === 'bottom') window.scrollTo(0, D.documentElement.scrollHeight);
    else if (dir === 'up') window.scrollBy(0, -Math.round(vh * 0.8));
    else window.scrollBy(0, Math.round(vh * 0.8));
    return { ok: true, y: Math.round(window.scrollY), moved: Math.round(window.scrollY - y0), h: D.documentElement.scrollHeight, vh: vh };
  }
  /* ================= forms: find them, describe them, fill them, search with them ================= */
  var FIELD = 'input,select,textarea,[contenteditable=""],[contenteditable=true],[role=searchbox],[role=combobox],[role=textbox]';
  function isSearchish(el) {
    var s = ((el.type || '') + ' ' + (el.name || '') + ' ' + (el.id || '') + ' ' + (el.getAttribute('aria-label') || '') + ' ' + (el.placeholder || '') + ' ' + (el.getAttribute('role') || '') + ' ' + (el.getAttribute('autocomplete') || '')).toLowerCase();
    if (/captcha|password|email|phone|username|login/.test(s) && !/search/.test(s)) return false;
    return /search|query|\bq\b|find|^text.*\bs\b/.test(s) || el.type === 'search' || (el.name === 'q' || el.name === 's' || el.name === 'k' || el.name === 'query' || el.name === 'search_query' || el.name === 'p' || el.name === 'wd' || el.name === 'text');
  }
  function fieldsOf(scope) {
    var fs = [], all = scope.querySelectorAll(FIELD);
    for (var i = 0; i < all.length; i++) {
      var e = all[i];
      if (e.tagName === 'INPUT' && /^(hidden|submit|button|reset|image)$/i.test(e.type)) continue;
      if (e.disabled || !vis(e)) continue;
      fs.push(e);
    }
    return fs;
  }
  /* forms on the page in a stable order; fields that sit outside any <form> but look like a search box become pseudo-forms */
  function formList() {
    var out = [], rs = roots(), used = [];
    for (var j = 0; j < rs.length; j++) {
      var fm; try { fm = rs[j].querySelectorAll('form,[role=search]'); } catch (e) { continue; }
      for (var i = 0; i < fm.length; i++) {
        var f = fm[i];
        if (!vis(f) && !fieldsOf(f).length) continue;
        var fs = fieldsOf(f);
        if (!fs.length) continue;
        fs.forEach(function (x) { used.push(x); });
        out.push({ el: f, fields: fs, search: f.getAttribute('role') === 'search' || fs.some(isSearchish) });
      }
      var loose; try { loose = rs[j].querySelectorAll('input[type=search],input[role=combobox],input[role=searchbox],[role=searchbox],input[name=q],input[name=search_query],input[type=text],input:not([type]),textarea'); } catch (e) { loose = []; }
      for (var k = 0; k < loose.length; k++) {
        var x = loose[k];
        if (used.indexOf(x) >= 0 || x.disabled || !vis(x) || !isSearchish(x)) continue;
        used.push(x);
        out.push({ el: x.closest('[role=search],header,nav') || x.parentElement, fields: [x], search: true, loose: true });
      }
    }
    return out;
  }
  function fieldInfo(e) {
    var k = kind(e), o = { r: refOf(e), k: k, l: labelOf(e) };
    if (e.name) o.n = e.name;
    if (/^input:/.test(k) && k !== 'input:password' && e.value) o.v = clip(e.value, 50);
    if (k === 'textarea' && e.value) o.v = clip(e.value, 50);
    if (k === 'select') { o.v = clip(e.options && e.selectedIndex >= 0 ? e.options[e.selectedIndex].text : '', 30); o.o = [].slice.call(e.options, 0, 10).map(function (x) { return clip(x.text, 24); }); }
    if (k === 'checkbox' || k === 'radio') o.c = !!e.checked;
    if (e.required) o.req = 1;
    return o;
  }
  function forms() {
    var fl = formList(), out = [];
    fl.forEach(function (f, i) {
      var b = f.el && f.el.querySelectorAll ? submitButton(f.el) : null;
      out.push({ f: i + 1, search: !!f.search, loose: !!f.loose, id: (f.el && (f.el.id || f.el.getAttribute('name') || f.el.getAttribute('aria-label'))) || '',
        action: f.el && f.el.action ? clip(f.el.action, 80) : '', method: f.el && f.el.method ? f.el.method : '',
        fields: f.fields.map(fieldInfo), submit: b ? { r: refOf(b), l: labelOf(b) } : null });
    });
    var lines = [];
    out.forEach(function (f) {
      lines.push('FORM ' + f.f + (f.search ? ' [search]' : '') + (f.id ? ' "' + f.id + '"' : '') + (f.action ? ' action=' + f.action : '') + (f.method ? ' ' + f.method : ''));
      f.fields.forEach(function (x) {
        lines.push('  [' + x.r + '] ' + x.k + ' "' + x.l + '"' + (x.n ? ' name=' + x.n : '') + (x.v ? ' value="' + x.v + '"' : '') + (x.c !== undefined ? (x.c ? ' [checked]' : ' [unchecked]') : '') + (x.req ? ' (required)' : '') + (x.o ? ' options: ' + x.o.join(' | ') : '') + (x.k === 'input:password' ? '  (password box: only the login tool fills it)' : ''));
      });
      if (f.submit) lines.push('  [' + f.submit.r + '] button "' + f.submit.l + '" (submit)');
    });
    return { ok: true, report: out.length ? 'FORMS ON THIS PAGE (' + out.length + '). Use fill_form {form, fields:{label: value}, submit:true}, or search_site {query} for a search box.\n' + lines.join('\n') : 'No forms or search boxes found on this page (it may still be loading, or it uses a custom widget: try read and look for a text field).' };
  }
  function norm(s) { return String(s == null ? '' : s).toLowerCase().replace(/[^a-z0-9]+/g, ' ').trim(); }
  function matchField(fields, key) {
    var k = norm(key), n = String(key).replace(/\D/g, ''), best = null, bv = 0;
    if (/^\d+$/.test(String(key).trim())) { var byr = byRef(+key); if (byr) return byr; }
    for (var i = 0; i < fields.length; i++) {
      var e = fields[i], cands = [labelOf(e), e.name, e.id, e.placeholder, e.getAttribute('aria-label'), e.type].map(norm), v = 0;
      cands.forEach(function (c, ci) { if (!c) return; if (c === k) v = Math.max(v, 10 - ci * 0.1); else if (c.indexOf(k) >= 0 || (k.indexOf(c) >= 0 && c.length > 2)) v = Math.max(v, 5 - ci * 0.1); });
      if (v > bv) { bv = v; best = e; }
    }
    return best;
  }
  function setField(e, v) {
    var k = kind(e);
    if (e.tagName === 'INPUT' && /^(password|hidden|file)$/i.test(e.type)) return 'refused (password, hidden and file fields cannot be filled by the assistant)';
    if (k === 'select') { var r = selectIn(e, v); return r.ok ? r.what : r.err; }
    if (k === 'checkbox') { var want = !(v === false || /^(false|no|off|0|unchecked)$/i.test(String(v))); if (e.checked !== want) realClick(e); return want ? 'checked' : 'unchecked'; }
    if (k === 'radio') {
      var grp = e.name ? e.form ? e.form.querySelectorAll('input[type=radio][name="' + e.name + '"]') : D.querySelectorAll('input[type=radio][name="' + e.name + '"]') : [e];
      var vv = norm(v);
      for (var i = 0; i < grp.length; i++) { var g = grp[i]; if (norm(g.value) === vv || norm(labelOf(g)) === vv || norm(labelOf(g)).indexOf(vv) >= 0) { if (!g.checked) realClick(g); return 'chose "' + labelOf(g) + '"'; } }
      return 'no radio option "' + v + '"';
    }
    if (!isTextField(e)) return 'not a field you can type into';
    return typeInto(e, v) ? 'typed' : 'could not type';
  }
  function fillForm(which, values, submit) {
    var fl = formList();
    if (!fl.length) return { ok: false, err: 'no forms on this page' };
    var f = null, w = String(which == null ? '' : which).trim();
    if (/^\d+$/.test(w) && fl[+w - 1]) f = fl[+w - 1];
    else if (/^search/i.test(w)) f = fl.filter(function (x) { return x.search; })[0];
    else if (w) f = fl.filter(function (x) { return norm(x.el.id || x.el.getAttribute('name') || x.el.getAttribute('aria-label')).indexOf(norm(w)) >= 0; })[0];
    if (!f) {
      var keys = Object.keys(values || {});
      var bestN = -1;
      fl.forEach(function (x) { var c = keys.filter(function (k) { return matchField(x.fields, k); }).length; if (c > bestN) { bestN = c; f = x; } });
    }
    if (!f) return { ok: false, err: 'form not found; run forms to list them' };
    var res = [], last = null, bad = 0;
    var entries = values && typeof values === 'object' ? (Array.isArray(values) ? values.map(function (p) { return [p.field || p.name || p.label || p.ref, p.value]; }) : Object.keys(values).map(function (k) { return [k, values[k]]; })) : [];
    entries.forEach(function (p) {
      var e = matchField(f.fields, p[0]);
      if (!e) { res.push('"' + p[0] + '": no such field'); bad++; return; }
      var r = setField(e, p[1]); res.push('"' + labelOf(e) + '": ' + r); last = e;
      if (/^(refused|no |not |could)/.test(r)) bad++;
    });
    var how = '';
    if (submit && last && bad < entries.length) how = ' then ' + go(last);
    else if (submit && !last) {
      var b = f.el.querySelectorAll ? submitButton(f.el) : null; if (b) { realClick(b); how = ' then clicked "' + labelOf(b) + '"'; }
    }
    return { ok: bad < entries.length || !entries.length, err: bad >= entries.length && entries.length ? res.join('; ') : undefined, what: 'form ' + (fl.indexOf(f) + 1) + ': ' + res.join('; ') + how };
  }
  /* find the page's own search box, type the query, and search: YouTube, Google, Wikipedia, shops, forums ... */
  function searchSite(query, which) {
    var cands = [], fl = formList();
    fl.forEach(function (f) { f.fields.forEach(function (e) { if (isTextField(e) && f.search) cands.push(e); }); });
    collect('input[type=search],input[role=combobox],[role=searchbox],input[name=q],input[name=search_query],input[type=text],input:not([type]),textarea').forEach(function (e) { if (isTextField(e) && isSearchish(e) && cands.indexOf(e) < 0) cands.push(e); });
    if (!cands.length) return { ok: false, err: 'no search box found on this page. Use read to look for a text field, or open the site\'s search page with the search tool.' };
    var score = function (e) {
      var s = ((e.type || '') + ' ' + (e.name || '') + ' ' + (e.id || '') + ' ' + (e.getAttribute('aria-label') || '') + ' ' + (e.placeholder || '')).toLowerCase(), v = 0;
      if (e.type === 'search') v += 4; if (/search/.test(s)) v += 3; if (/^q$|search_query/.test(e.name || '')) v += 2;
      if (inView(e)) v += 2; if (e.closest('header,[role=banner],[role=search],nav')) v += 4;
      if (e.tagName === 'TEXTAREA' && !/search|q/.test(s)) v -= 2;
      return v;
    };
    if (which != null && String(which) !== '' && byRef(+which)) cands = [byRef(+which)];
    cands.sort(function (a, b) { return score(b) - score(a); });
    var e = cands[0];
    try { e.scrollIntoView({ block: 'center' }); } catch (x) {}
    typeInto(e, query);
    var how = go(e);
    return { ok: true, what: 'searched this site for "' + clip(query, 60) + '" using "' + labelOf(e) + '" (' + how + ')' };
  }
  /* click by what it says: "Sign in", "Next", "Add to cart" ... exact match first, then starts-with, then contains */
  function clickText(text, nth) {
    var t = norm(text);
    if (!t) return { ok: false, err: 'click_text needs text' };
    var list = collect(), ex = [], st = [], ct = [];
    list.forEach(function (e) {
      var l = norm(labelOf(e)); if (!l) return;
      if (l === t) ex.push(e); else if (l.indexOf(t) === 0) st.push(e); else if (l.indexOf(t) >= 0) ct.push(e);
    });
    var m = ex.concat(st, ct), i = Math.max(0, (nth || 1) - 1);
    if (!m.length) return { ok: false, err: 'nothing clickable says "' + text + '" on this page (use read to see what is there)' };
    if (!m[i]) return { ok: false, err: 'only ' + m.length + ' match(es) for "' + text + '"' };
    var el = m[i], what = describe(el), note = realClick(el);
    return { ok: true, what: 'clicked ' + what + (m.length > 1 ? ' (' + m.length + ' matches; this was number ' + (i + 1) + ', say nth to pick another)' : '') + note };
  }
  var KEYS = { Enter: 13, Escape: 27, Tab: 9, ArrowDown: 40, ArrowUp: 38, ArrowLeft: 37, ArrowRight: 39, PageDown: 34, PageUp: 33, Home: 36, End: 35, Backspace: 8, Delete: 46, Space: 32 };
  function press(key, n) {
    var k = String(key || '').replace(/^space$/i, 'Space'); k = k.charAt(0).toUpperCase() + k.slice(1);
    k = k.replace(/^Esc$/, 'Escape').replace(/^Return$/, 'Enter').replace(/^Down$/, 'ArrowDown').replace(/^Up$/, 'ArrowUp').replace(/^Left$/, 'ArrowLeft').replace(/^Right$/, 'ArrowRight').replace(/^Pagedown$/, 'PageDown').replace(/^Pageup$/, 'PageUp');
    if (!(k in KEYS)) return { ok: false, err: 'key must be one of: ' + Object.keys(KEYS).join(', ') };
    var el = n ? byRef(n) : (D.activeElement && D.activeElement !== D.body ? D.activeElement : D.body);
    if (!el) return { ok: false, err: 'no element with ref ' + n };
    if (n) { try { el.focus(); } catch (e) {} }
    var kk = k === 'Space' ? ' ' : k, unhandled = true;
    ['keydown', 'keypress', 'keyup'].forEach(function (t) {
      var ok = el.dispatchEvent(new KeyboardEvent(t, { key: kk, code: k === 'Space' ? 'Space' : k, keyCode: KEYS[k], which: KEYS[k], bubbles: true, cancelable: true }));
      if (t === 'keydown' && !ok) unhandled = false;
    });
    var extra = '';
    if (unhandled) {
      if (k === 'Enter' && (el.form || el.closest && el.closest('form')) && isTextField(el)) extra = ' (' + go(el) + ')';
      else if (k === 'PageDown' || k === 'Space') { window.scrollBy(0, Math.round(window.innerHeight * 0.8)); extra = ' (scrolled)'; }
      else if (k === 'PageUp') { window.scrollBy(0, -Math.round(window.innerHeight * 0.8)); extra = ' (scrolled)'; }
      else if (k === 'Home') { window.scrollTo(0, 0); extra = ' (scrolled to top)'; }
      else if (k === 'End') { window.scrollTo(0, D.documentElement.scrollHeight); extra = ' (scrolled to bottom)'; }
      else if (k === 'Enter' && el.tagName !== 'BODY' && /^(A|BUTTON|SUMMARY)$/.test(el.tagName)) { realClick(el); extra = ' (clicked)'; }
    }
    return { ok: true, what: 'pressed ' + k + extra };
  }
  /* every link on the page (not just the first screenful), optionally filtered by words */
  function links(filter, max) {
    var f = norm(filter), seen = {}, out = [], list = collect('a[href]'), total = 0;
    list.forEach(function (a) {
      var l = labelOf(a), h = ''; try { h = a.href; } catch (e) {}
      if (!h || /^javascript:/i.test(h)) return;
      var key = l + '|' + h; if (seen[key]) return; seen[key] = 1;
      if (f && norm(l + ' ' + h).indexOf(f) < 0) return;
      total++;
      if (out.length < (max || 40)) out.push('[' + refOf(a) + '] ' + l + ' -> ' + clip(h, 100));
    });
    return { ok: true, report: 'LINKS' + (f ? ' matching "' + filter + '"' : '') + ' (' + out.length + ' of ' + total + ' shown; use the number as ref with click):\n' + (out.join('\n') || '(none)') };
  }
  /* ---- login fill: called by the browser with credentials it released for exactly this host ---- */
  function fieldsForLogin() {
    var pw = [].filter.call(D.querySelectorAll('input[type=password]'), function (e) { return !e.disabled && vis(e); });
    var cand = [].filter.call(D.querySelectorAll('input'), function (e) {
      var ty = (e.type || 'text').toLowerCase();
      return !e.disabled && !e.readOnly && /^(text|email|tel|)$/.test(ty) && vis(e);
    });
    var user = null, scope = pw.length ? (pw[0].form || D) : D;
    var inScope = cand.filter(function (e) { return scope === D || e.form === scope; });
    var score = function (e) {
      var s = (e.autocomplete || '') + ' ' + (e.name || '') + ' ' + (e.id || '') + ' ' + (e.getAttribute('aria-label') || '') + ' ' + (e.placeholder || '');
      s = s.toLowerCase();
      var v = 0;
      if (/username|email/.test(e.autocomplete || '')) v += 5;
      if (/user|email|login|account|mail|phone|identifier/.test(s)) v += 3;
      if (/search|query|captcha|code/.test(s)) v -= 6;
      if (pw.length && (e.compareDocumentPosition(pw[0]) & Node.DOCUMENT_POSITION_FOLLOWING)) v += 2;
      return v;
    };
    inScope.sort(function (a, b) { return score(b) - score(a); });
    if (inScope.length && score(inScope[0]) > 0) user = inScope[0];
    return { pw: pw, user: user };
  }
  function fill(host, u, p, submit) {
    if (location.hostname.toLowerCase().replace(/\.$/, '') !== String(host).toLowerCase()) return { ok: false, err: 'page host changed' };
    var f = fieldsForLogin(), did = [];
    if (!f.pw.length && !f.user) return { ok: false, err: 'no login fields on this page' };
    if (f.user && u) { f.user.focus(); setVal(f.user, u); did.push('username'); }
    if (f.pw.length && p) { f.pw[0].focus(); setVal(f.pw[0], p); did.push('password'); }
    if (!did.length) return { ok: false, err: 'nothing to fill' };
    var step = !f.pw.length;
    if (submit) {
      var last = f.pw.length ? f.pw[0] : f.user, form = last.form, btn = null;
      if (form) btn = form.querySelector('button[type=submit],input[type=submit],button:not([type])');
      if (btn && vis(btn)) btn.click();
      else if (!submitOf(last)) pressEnter(last);
    }
    return { ok: true, filled: did, step_only: step, submitted: !!submit };
  }
  window.__acds = { read: read, click: click, type: type, select: select, scroll: scroll, fill: fill,
                    forms: forms, fillForm: fillForm, searchSite: searchSite, clickText: clickText, press: press, links: links };
})();

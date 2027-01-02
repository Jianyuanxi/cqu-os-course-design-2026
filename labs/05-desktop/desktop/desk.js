'use strict'
const $ = (s) => document.querySelector(s)
const work = $('#work'),
  dock = $('#dock'),
  menu = $('#menu'),
  dialog = $('#dialog')
const escapeText = (s) =>
  String(s)
    .replaceAll('&', '&amp;')
    .replaceAll('<', '&lt;')
    .replaceAll('>', '&gt;')
    .replaceAll('"', '&quot;')
const bytes = (s) => new TextEncoder().encode(s).length
const number = (n) => n.toLocaleString('en-US')
const joinPath = (dir, name) => (dir === '/' ? '/' + name : dir.replace(/\/+$/, '') + '/' + name)
const parentDir = (p) => {
  if (!p || p === '/') return '/'
  const parts = p.replace(/\/+$/, '').split('/').filter(Boolean)
  parts.pop()
  return parts.length ? '/' + parts.join('/') : '/'
}
const wins = new Map()
const settings = { scene: 'dusk', mode: 'light', clock: true, syncCwd: true }
try {
  Object.assign(settings, JSON.parse(localStorage.getItem('miniEuler.desktop')))
} catch {}
let z = 2,
  active = '',
  last,
  state,
  usage,
  tab = 'overview',
  mmu = '',
  pageBusy = false,
  noticeId,
  dirty = false,
  opened = '',
  original = null,
  originalVersion = null,
  editorConflict = null,
  editorBaseDir = '/',
  fsVersion = 0,
  cwd = '/',
  currentDir = '/',
  fsView = 'dir',
  fsMeta = { usedNodes: 0, maxNodes: 63, fileCount: 0, dirCount: 0 },
  syncBusy = false

function notify(msg) {
  clearTimeout(noticeId)
  $('#notice').textContent = msg
  $('#notice').hidden = false
  noticeId = setTimeout(() => ($('#notice').hidden = true), 3500)
}
async function api(op, params = {}) {
  const res = await fetch('/api', {
    method: 'POST',
    headers: { 'Content-Type': 'application/json' },
    body: JSON.stringify({ op, ...params }),
  })
  const data = await res.json()
  if (!res.ok) throw Error(data.error)
  return data.value
}
const cmd = (line) => api('cmd', { line })
function saveSettings() {
  try {
    localStorage.setItem('miniEuler.desktop', JSON.stringify(settings))
  } catch {}
}
function time() {
  const date = new Date(),
    now = date.toLocaleTimeString('zh-CN', { hour: '2-digit', minute: '2-digit', hour12: false })
  const day = date.toLocaleDateString('zh-CN', { month: 'long', day: 'numeric', weekday: 'long' })
  $('#clock time').textContent = now
  $('#clock span').textContent = day
  $('#date').textContent = day + '  ' + now
}
function applySettings() {
  document.body.dataset.mode = settings.mode
  document.body.dataset.scene = settings.scene
  $('#clock').hidden = !settings.clock
  paintScene(settings.scene)
  saveSettings()
}
function pop(anchor, items) {
  if (!menu.hidden && anchor === menu.anchor) {
    hideMenu()
    return
  }
  hideMenu()
  menu.hidden = false
  menu.anchor = anchor
  anchor.classList.add('current')
  menu.replaceChildren()
  for (const item of items) {
    if (!item) {
      menu.append(document.createElement('hr'))
      continue
    }
    const [title, fn, id] = item,
      b = document.createElement('button')
    b.innerHTML = (id ? badge(id) : '') + escapeText(title)
    b.onclick = () => {
      hideMenu()
      fn()
    }
    menu.append(b)
  }
  const a = anchor.getBoundingClientRect(),
    bounds = menu.getBoundingClientRect()
  menu.style.left = Math.max(9, Math.min(a.left, innerWidth - bounds.width - 10)) + 'px'
  menu.style.top = (a.top > innerHeight / 2 ? a.top - bounds.height - 12 : a.bottom + 5) + 'px'
}
function hideMenu() {
  menu.hidden = true
  menu.anchor?.classList.remove('current')
}
function launcher(el) {
  pop(
    el,
    Object.keys(apps)
      .slice(1)
      .map((id) => [apps[id], () => show(id), id]),
  )
}
function fullscreen() {
  if (!document.fullscreenEnabled) return notify('浏览器未允许全屏')
  ;(document.fullscreenElement
    ? document.exitFullscreen()
    : document.documentElement.requestFullscreen()
  ).catch(() => notify('浏览器未允许全屏'))
}
function topbar() {
  $('#bar').innerHTML =
    `<button class="brand">${logo(true)}miniEuler</button><button class="wide" id="focusName">桌面</button><button class="wide" id="filemenu">文件</button><button class="wide" id="viewmenu">显示</button><button class="wide" id="winmenu">窗口</button><span class="spacer"></span><button id="connection"><i class="online offline" id="status"></i><span id="connectionText">连接中</span></button><button class="optional" id="full" title="全屏" aria-label="全屏">${icon('expand', 16)}</button><button id="prefs" title="系统设置" aria-label="桌面设置">${icon('settings', 18)}</button><time id="date"></time>`
  $('.brand').onclick = (e) => launcher(e.currentTarget)
  $('#focusName').onclick = (e) => launcher(e.currentTarget)
  $('#filemenu').onclick = (e) =>
    pop(e.currentTarget, [
      ['新建文件', () => newFile()],
      ['新建文件夹', () => newFolder()],
      ['打开文件管理器', () => show('files')],
      ['保存文稿', saveFile],
      null,
      ['打开终端', () => show('term')],
    ])
  $('#viewmenu').onclick = (e) =>
    pop(e.currentTarget, [
      ['切换全屏', fullscreen],
      ['显示桌面', hideAll],
      ['系统设置', () => show('settings')],
    ])
  $('#winmenu').onclick = (e) =>
    pop(e.currentTarget, [
      [active ? '最小化当前窗口' : '显示全部窗口', () => (active ? minimize(active) : restoreAll())],
      ['还原初始布局', reset],
      null,
      ...[...wins.keys()].map((id) => [apps[id], () => show(id), id]),
    ])
  $('#connection').onclick = () => show('about')
  $('#prefs').onclick = () => show('settings')
  $('#full').onclick = fullscreen
  time()
  setInterval(time, 1000)
  for (const [id, label] of Object.entries(apps)) {
    if (id === 'about') dock.append(document.createElement('i'))
    const b = document.createElement('button')
    b.setAttribute('aria-label', label)
    b.dataset.app = id
    b.innerHTML = badge(id)
    b.onclick = () => (id === 'launch' ? launcher(b) : show(id))
    dock.append(b)
  }
}
function sync() {
  $('#focusName').textContent = apps[active] || '桌面'
  for (const b of dock.querySelectorAll('button'))
    b.setAttribute('aria-pressed', wins.has(b.dataset.app))
  for (const [id, el] of wins) el.classList.toggle('active', id === active)
}
function focusWin(id) {
  const el = wins.get(id)
  if (!el) return
  el.hidden = false
  el.style.zIndex = ++z
  active = id
  sync()
}
function nextWin() {
  const el = [...wins.values()]
    .filter((el) => !el.hidden)
    .sort((a, b) => b.style.zIndex - a.style.zIndex)[0]
  active = el?.id || ''
  sync()
}
function minimize(id) {
  wins.get(id).hidden = true
  nextWin()
}
function hideAll() {
  wins.forEach((el) => (el.hidden = true))
  nextWin()
}
function restoreAll() {
  wins.forEach((el) => (el.hidden = false))
  nextWin()
}
function closeWin(id) {
  const close = () => {
    wins.get(id)?.remove()
    wins.delete(id)
    if (id === 'edit') {
      dirty = false
      opened = ''
      original = null
      originalVersion = null
      editorConflict = null
    }
    nextWin()
  }
  if (id === 'edit' && dirty)
    ask('放弃未保存的修改？', '关闭后会丢失当前文稿中的修改。', '放弃修改', close, true)
  else close()
}
function box(el, rect) {
  const W = work.clientWidth,
    H = work.clientHeight
  let [x, y, w, h] = rect
  w = Math.min(W, Math.max(Math.min(W, 330), w))
  h = Math.min(H, Math.max(Math.min(H, 225), h))
  x = Math.max(0, Math.min(W - w, x))
  y = Math.max(0, Math.min(H - h, y))
  Object.assign(el.style, { left: x + 'px', top: y + 'px', width: w + 'px', height: h + 'px' })
}
const bounds = (el) => [el.offsetLeft, el.offsetTop, el.offsetWidth, el.offsetHeight]
function layout(el) {
  const W = work.clientWidth,
    H = work.clientHeight
  if (el.max) return box(el, [3, 3, W - 6, H - 6])
  if (W < 630) return box(el, [6, 8, W - 12, el.id === 'monitor' ? Math.min(H - 16, 490) : H - 16])
  if (W < 980 && el.id === 'monitor') return box(el, [(W - 610) / 2, H * 0.06, 610, 409])
  if (W < 980 && el.id === 'term') return box(el, [W - 485, H - 290, 455, 274])
  const w = Math.min(672, W * 0.477),
    h = Math.min(412, H * 0.74)
  const specs = { files: [610, 420], settings: [478, 350], about: [385, 365], edit: [515, 420] }
  if (el.id === 'monitor' && W >= 980)
    return box(el, [W * 0.308 - w / 2, H * 0.115, w, Math.max(385, h)])
  if (el.id === 'term' && W >= 980) {
    const tw = Math.min(490, W * 0.356),
      th = Math.min(274, H * 0.426)
    return box(el, [W * 0.744 - tw / 2, H * 0.937 - th, tw, th])
  }
  const [width, height] = specs[el.id] || (el.id === 'monitor' ? [610, 415] : [445, 287])
  box(el, [(W - width) / 2, (H - height) / 2, width, height])
}
function maximize(el) {
  if (el.max) {
    box(el, el.saved)
    el.max = false
  } else {
    el.saved = bounds(el)
    el.max = true
    layout(el)
  }
}
function draggable(el, handle, resize = false) {
  handle.onpointerdown = (e) => {
    if (e.button || e.target.closest('button') || el.max || innerWidth < 581) return
    const [x, y, w, h] = bounds(el),
      sx = e.clientX,
      sy = e.clientY
    handle.setPointerCapture(e.pointerId)
    handle.onpointermove = (ev) => {
      const dx = ev.clientX - sx,
        dy = ev.clientY - sy
      box(
        el,
        resize
          ? [x, y, Math.min(work.clientWidth - x, w + dx), Math.min(work.clientHeight - y, h + dy)]
          : [x + dx, y + dy, w, h],
      )
    }
    handle.onlostpointercapture = () => (handle.onpointermove = null)
  }
}
function reset() {
  hideAll()
  show('monitor')
  if (innerWidth >= 980) show('term')
  for (const el of wins.values()) {
    el.max = false
    layout(el)
  }
}
function show(id) {
  hideMenu()
  if (!wins.has(id)) {
    const el = document.createElement('section')
    el.id = id
    el.className = 'window'
    el.setAttribute('aria-label', apps[id])
    el.innerHTML = `<div class="title"><div class="lights"><button aria-label="关闭">×</button><button aria-label="最小化">−</button><button aria-label="最大化">+</button></div><span>${apps[id]}</span><aside></aside></div><div class="sheet"></div><div class="resize"></div>`
    wins.set(id, el)
    work.append(el)
    layout(el)
    const title = el.querySelector('.title'),
      [c, m, a] = el.querySelectorAll('.lights button')
    c.onclick = () => closeWin(id)
    m.onclick = () => minimize(id)
    a.onclick = () => maximize(el)
    title.ondblclick = (e) => {
      if (!e.target.closest('button')) maximize(el)
    }
    draggable(el, title)
    draggable(el, el.querySelector('.resize'), true)
    el.addEventListener('pointerdown', () => focusWin(id))
    if (id === 'term') terminal(el)
    if (id === 'monitor') monitor(el)
    if (id === 'edit') editor(el)
    if (id === 'about') about()
    if (id === 'settings') preferences()
  }
  focusWin(id)
  if (id === 'term') $('#term input').focus()
  if (id === 'files') files()
  if (id === 'monitor') renderMonitor()
}
function ask(title, body, ok, handler, danger = false, fields = '') {
  dialog.innerHTML = `<form><h2>${escapeText(title)}</h2>${body ? '<p>' + escapeText(body) + '</p>' : ''}${fields}<div class="row"><button type="button">取消</button><button class="${danger ? 'danger' : 'primary'}">${ok}</button></div></form>`
  dialog.querySelector('[type=button]').onclick = () => dialog.close()
  dialog.querySelector('form').onsubmit = (e) => {
    e.preventDefault()
    const values = Object.fromEntries(new FormData(e.target))
    dialog.close()
    handler(values)
  }
  dialog.showModal()
  dialog.querySelector('input')?.focus()
}
const field = (label, key, val = '', params = '') =>
  `<label>${label}<input name="${key}" value="${escapeText(val)}" class="field" required ${params}></label>`
function fail(err) {
  notify(err.message || '无法连接本地桌面')
}
function updateTermCwd() {
  const pill = $('#term .termCwd')
  if (pill) {
    pill.textContent = cwd
    pill.title = '当前工作目录：' + cwd
  }
}
async function syncFromKernel(prevVer, prevCwd, next) {
  if (syncBusy) return
  syncBusy = true
  try {
    if (settings.syncCwd && next.cwd !== prevCwd) {
      currentDir = next.cwd
    }
    if (wins.has('files') && (next.fsVersion !== prevVer || (settings.syncCwd && next.cwd !== prevCwd))) {
      await files()
    }
    if (opened && next.fsVersion !== prevVer) {
      await checkEditorExternalChange()
    }
  } finally {
    syncBusy = false
  }
}
async function poll() {
  if (pageBusy) return
  pageBusy = true
  try {
    const next = await api('state')
    last = state
    state = next
    const prevVer = fsVersion
    const prevCwd = cwd
    if (typeof next.fsVersion === 'number') fsVersion = next.fsVersion
    if (typeof next.cwd === 'string') cwd = next.cwd
    if (typeof next.maxNodes === 'number') {
      fsMeta = {
        usedNodes: next.usedNodes,
        maxNodes: next.maxNodes,
        fileCount: next.fileCount,
        dirCount: next.dirCount,
      }
    }
    if (prevVer === 0 && settings.syncCwd) currentDir = cwd
    updateTermCwd()
    const idle = (v) => v.tasks.find((t) => t.pid === 1)?.ticks || 0
    if (last && state.tick > last.tick)
      usage = Math.max(
        0,
        Math.min(100, 100 - (100 * (idle(state) - idle(last))) / (state.tick - last.tick)),
      )
    $('#status').classList.remove('offline')
    $('#connectionText').textContent = 'QEMU'
    renderMonitor()
    if (prevVer !== 0 && (fsVersion !== prevVer || cwd !== prevCwd)) {
      syncFromKernel(prevVer, prevCwd, next)
    }
  } catch (err) {
    if (!$('#status').classList.contains('offline')) fail(err)
    $('#status').classList.add('offline')
    $('#connectionText').textContent = '已断开'
  } finally {
    pageBusy = false
  }
}
const detail = (name, val) => `<div class="detail"><span>${name}</span><span>${val}</span></div>`
function monitor(el) {
  el.querySelector('.sheet').outerHTML =
    '<div class="frame"><div class="side"></div><div class="sheet"></div></div>'
  const side = $('#monitor .side')
  for (const [key, label] of Object.entries({
    overview: '系统概览',
    tasks: '任务管理',
    ram: '内存',
    layers: '地址映射',
  })) {
    const b = document.createElement('button')
    b.dataset.tab = key
    b.innerHTML = icon(key) + label
    b.onclick = () => {
      tab = key
      renderMonitor()
    }
    side.append(b)
  }
  side.insertAdjacentHTML('beforeend', '<div class="spacer"></div><small>ARM64 · 单核</small>')
  el.querySelector('aside').innerHTML =
    '<button title="刷新" aria-label="刷新">' + icon('refresh', 15) + '</button>'
  el.querySelector('aside button').onclick = () => (tab === 'layers' ? getMMU() : poll())
}
async function getMMU() {
  try {
    mmu = await cmd('mmu')
    renderMonitor()
  } catch (err) {
    fail(err)
  }
}
function meter(val) {
  return `<div class="meter"><div style="width:${val || 0}%"></div></div>`
}
function renderMonitor() {
  const el = $('#monitor .sheet')
  if (!el || wins.get('monitor').hidden || el.querySelector('button:active')) return
  for (const b of $('#monitor .side').querySelectorAll('button'))
    b.classList.toggle('selected', b.dataset.tab === tab)
  if (!state) {
    el.textContent = '正在读取内核状态…'
    return
  }
  const { tasks, tick, total, used, free, largest, peak, blocks } = state
  const ratio = (used / total) * 100
  const overview = tab === 'overview'
  if (tab === 'layers') {
    el.innerHTML =
      '<h1>地址映射</h1><pre>' +
      escapeText(mmu || '正在探测…') +
      '</pre><small>R 读取　 W 写入　 X 执行</small>'
    if (!mmu && !el.requested) {
      el.requested = true
      getMMU()
    }
    return
  }
  if (tab === 'ram') {
    el.innerHTML =
      `<h1>内核堆</h1><div class="memory">${(used / 1024).toFixed(2)} <small>/ ${total / 1024} KiB</small></div>${meter(ratio)}` +
      [
        ['已用字节', used],
        ['剩余字节', free],
        ['最大可申请块', largest],
        ['使用峰值', peak],
        ['活动块数', blocks],
      ]
        .map(([k, v]) => detail(k, number(v)))
        .join('')
    return
  }
  const controls = `<div class="row"><h1>${overview ? '系统概览' : '任务管理'}</h1><span class="spacer"></span><button class="primary" data-act="create">${icon('add', 15)}新建任务</button></div>`
  const metrics = `<div class="readings"><div><small>CPU 使用率</small><strong>${usage == null ? '—' : usage.toFixed(1) + '%'}</strong>${meter(usage)}</div><div><small>内核堆</small><strong>${ratio.toFixed(1)}%</strong>${meter(ratio)}</div><div><small>时钟节拍</small><strong>${number(tick)}</strong><small class="extra">Tick</small></div></div>
 <div class="row sectionTitle"><h3>活动任务 · ${tasks.length}</h3><span class="spacer"></span><button data-act="more">管理${icon('right', 13)}</button></div>`
  const rows = (overview ? tasks.slice(0, 4) : tasks)
    .map(
      (t) =>
        `<tr><td><div class="taskName">${icon(t.pid === 0 ? 'term' : t.pid === 1 ? 'cpu' : 'tasks', 15)}${escapeText(t.name)}</div></td><td>${t.pid}</td><td><span class="state ${t.status}">${{ READY: '就绪', RUN: '运行', WAIT: '等待', SLEEP: '休眠', SUSPEND: '挂起' }[t.status] || t.status}</span></td><td>${overview ? t.effective : t.base + ' / ' + t.effective}</td><td class="opt">${number(t.ticks)}</td>${overview ? '' : '<td>' + (t.pid < 2 ? '<small>系统</small>' : '<button data-act="change" data-id="' + t.pid + '">调整</button><button data-act="kill" data-id="' + t.pid + '">结束</button>') + '</td>'}</tr>`,
    )
    .join('')
  const focused = el.contains(document.activeElement) ? document.activeElement.dataset : null
  const scroll = el.scrollTop
  el.innerHTML =
    controls +
    (overview ? metrics : '') +
    `<table><thead><tr><th>任务名称</th><th>PID</th><th>状态</th><th>${overview ? '优先级' : '基础 / 有效'}</th><th class="opt">采样数</th>${overview ? '' : '<th>操作</th>'}</tr></thead><tbody>${rows}</tbody></table>`
  if (focused?.act)
    el.querySelector(
      '[data-act=' + focused.act + ']' + (focused.id ? '[data-id="' + focused.id + '"]' : ''),
    )?.focus({ preventScroll: true })
  el.scrollTop = scroll
}
async function taskCommand(line) {
  try {
    const text = await cmd(line)
    if (!/^(created |killed |pid=)/.test(text)) throw Error(text)
    tab = 'tasks'
    await poll()
  } catch (err) {
    fail(err)
  }
}
function taskAction(action, pid) {
  if (action === 'more') {
    tab = 'tasks'
    renderMonitor()
    return
  }
  const t = state.tasks.find((t) => t.pid === pid)
  const priority = field(
    '优先级（0–62，数字越小越优先）',
    'priority',
    t?.base ?? 30,
    'type="number" min="0" max="62"',
  )
  if (action === 'create')
    ask(
      '新建周期任务',
      '每轮运行至下一次时钟中断，然后休眠 20 个 Tick。',
      '创建',
      ({ name, priority }) => {
        if (bytes(name) > 15 || /\s/.test(name)) return notify('名称不能含空格，最长 15 字节')
        taskCommand('create ' + name + ' ' + priority)
      },
      false,
      field('任务名称', 'name', '', 'maxlength="15" placeholder="worker"') + priority,
    )
  if (action === 'change' && t)
    ask(
      '调整优先级',
      t.name + ' · PID ' + pid,
      '应用',
      (v) => taskCommand('prio ' + pid + ' ' + v.priority),
      false,
      priority,
    )
  if (action === 'kill' && t)
    ask(
      '结束任务？',
      t.name + ' · PID ' + pid + ' 将停止运行，内核会回收任务栈。',
      '结束',
      () => taskCommand('kill ' + pid),
      true,
    )
}
function terminal(el) {
  el.querySelector('aside').innerHTML = `<span class="termCwd" title="当前工作目录：${escapeText(cwd)}">${escapeText(cwd)}</span>`
  const body = el.querySelector('.sheet')
  body.className = 'console'
  const prompt = '<b>miniEuler</b> <em>#</em> '
  body.innerHTML = `<div class="fetch">${logo()}<div><strong>miniEuler</strong> <span>· ARM64</span><br><em>Kernel</em>　UniProton / lab10<br><em>Machine</em> QEMU virt · Cortex-A53<br><em>Shell</em>　 PL011 UART · RAMFS<div class="swatches">${['#ef7372', '#f9c168', '#81dca2', '#60c8df', '#6095ed', '#b899f8', '#e6ecff'].map((c) => '<i style="background:' + c + '"></i>').join('')}</div></div></div><div class="log"></div><form>${prompt}<input aria-label="终端命令" spellcheck="false" autocomplete="off" placeholder="输入 help 查看命令"></form>`
  const input = body.querySelector('input'),
    log = body.querySelector('.log')
  const history = []
  let index = 0
  const scroll = () => (body.scrollTop = body.scrollHeight)
  input.onkeydown = (e) => {
    if (e.isComposing) return
    if (e.key === 'ArrowUp' || e.key === 'ArrowDown') {
      e.preventDefault()
      index = Math.max(0, Math.min(history.length, index + (e.key === 'ArrowUp' ? -1 : 1)))
      input.value = history[index] || ''
    }
    if (e.key === 'l' && e.ctrlKey) {
      e.preventDefault()
      log.textContent = ''
      body.querySelector('.fetch')?.remove()
    }
  }
  body.onclick = () => {
    if (!getSelection().toString()) input.focus()
  }
  body.querySelector('form').onsubmit = async (e) => {
    e.preventDefault()
    const line = input.value
    if (!line || input.disabled) return
    history.push(line)
    index = history.length
    input.value = ''
    if (line === 'clear') {
      log.textContent = ''
      body.querySelector('.fetch')?.remove()
      return
    }
    const row = document.createElement('div')
    row.innerHTML = prompt + escapeText(line)
    log.append(row)
    scroll()
    input.disabled = true
    try {
      row.append('\n' + (await cmd(line)))
      await poll()
    } catch (err) {
      row.append('\n' + err.message)
    } finally {
      input.disabled = false
      scroll()
      if (active === 'term' && !dialog.open) input.focus()
    }
  }
}
function renderBreadcrumbs(path) {
  const parts = path.split('/').filter(Boolean)
  let acc = ''
  const items = [
    `<button data-act="cd" data-path="/" class="${parts.length === 0 ? 'here' : ''}" aria-label="根目录">${icon('home', 13)}/</button>`,
  ]
  for (let i = 0; i < parts.length; ++i) {
    acc += '/' + parts[i]
    items.push('<span class="sep">/</span>')
    items.push(
      `<button data-act="cd" data-path="${escapeText(acc)}" class="${i === parts.length - 1 ? 'here' : ''}">${escapeText(parts[i])}</button>`,
    )
  }
  return `<div class="crumbs" aria-label="当前路径">${items.join('')}</div>`
}
let fileVersion = 0
async function files() {
  const ver = ++fileVersion
  const el = $('#files .sheet')
  if (!el) return
  try {
    let htmlHead = ''
    let bodyHtml = ''
    if (fsView === 'tree') {
      const tree = await api('tree', { path: '/' })
      if (ver !== fileVersion || !el.isConnected) return
      fsVersion = tree.version
      fsMeta = {
        usedNodes: tree.usedNodes,
        maxNodes: tree.maxNodes,
        fileCount: tree.fileCount,
        dirCount: tree.dirCount,
      }
      htmlHead = `<p class="sub fsMetaText" style="margin:6px 0 11px">${fsMeta.usedNodes} / ${fsMeta.maxNodes} 节点 · 目录 ${fsMeta.dirCount} · 文件 ${fsMeta.fileCount} · 同步 v${fsVersion}</p>`
      bodyHtml = !tree.nodes.length
        ? `<div class="empty">${icon('folder', 52)}<h3>目录为空</h3><small>新建文件或文件夹，或在终端使用 mkdir / touch 命令。</small></div>`
        : `<table><thead><tr><th>层级路径</th><th>大小</th><th>操作</th></tr></thead><tbody>${tree.nodes
            .map(
              (n) =>
                `<tr><td><button class="${n.type === 'dir' ? 'dirName' : 'fileName'} treeIndent" style="padding-left:${n.depth * 16}px" data-act="${n.type === 'dir' ? 'cd' : 'open'}" data-path="${escapeText(n.path)}">${icon(n.type === 'dir' ? 'folder' : 'file', 15)}${escapeText(n.name)}${n.type === 'dir' ? '/' : ''}</button></td><td>${n.type === 'dir' ? '目录' : n.size}</td><td><div class="rowOps"><button data-act="move" data-path="${escapeText(n.path)}" data-type="${n.type}" title="重命名或移动" aria-label="重命名或移动 ${escapeText(n.name)}">${icon('move', 14)}</button><button data-act="remove" data-path="${escapeText(n.path)}" data-type="${n.type}" title="删除" aria-label="删除 ${escapeText(n.name)}">${icon('remove', 14)}</button></div></td></tr>`,
            )
            .join('')}</tbody></table>`
    } else {
      let data
      try {
        data = await api('list', { path: currentDir })
      } catch (err) {
        if (currentDir !== '/') {
          currentDir = cwd && cwd !== currentDir ? cwd : '/'
          data = await api('list', { path: currentDir })
        } else throw err
      }
      if (ver !== fileVersion || !el.isConnected) return
      currentDir = data.path
      fsVersion = data.version
      fsMeta = {
        usedNodes: data.usedNodes,
        maxNodes: data.maxNodes,
        fileCount: data.fileCount,
        dirCount: data.dirCount,
      }
      htmlHead =
        renderBreadcrumbs(currentDir) +
        `<p class="sub fsMetaText" style="margin:2px 0 11px">${data.entries.length} 项 · ${fsMeta.usedNodes} / ${fsMeta.maxNodes} 节点（目录 ${fsMeta.dirCount} · 文件 ${fsMeta.fileCount}）· 同步 v${fsVersion}</p>`
      bodyHtml = !data.entries.length
        ? `<div class="empty">${icon('folder', 52)}<h3>目录为空</h3><small>新建文件或文件夹，或在终端使用 mkdir / touch 命令。</small></div>`
        : `<table><thead><tr><th>名称</th><th>大小</th><th>操作</th></tr></thead><tbody>${data.entries
            .map(
              (f) =>
                `<tr><td><button class="${f.type === 'dir' ? 'dirName' : 'fileName'}" data-act="${f.type === 'dir' ? 'cd' : 'open'}" data-path="${escapeText(f.path)}">${icon(f.type === 'dir' ? 'folder' : 'file', 15)}${escapeText(f.name)}${f.type === 'dir' ? '/' : ''}</button></td><td>${f.type === 'dir' ? '目录' : f.size}</td><td><div class="rowOps"><button data-act="move" data-path="${escapeText(f.path)}" data-type="${f.type}" title="重命名或移动" aria-label="重命名或移动 ${escapeText(f.name)}">${icon('move', 14)}</button><button data-act="remove" data-path="${escapeText(f.path)}" data-type="${f.type}" title="删除" aria-label="删除 ${escapeText(f.name)}">${icon('remove', 14)}</button></div></td></tr>`,
            )
            .join('')}</tbody></table>`
    }
    el.innerHTML =
      `<div class="row fsHead"><h2>内存文件</h2><span class="spacer"></span><div class="fsTools">` +
      `<button data-act="up" title="上级目录" aria-label="上级目录"${currentDir === '/' || fsView === 'tree' ? ' disabled' : ''}>${icon('up', 15)}</button>` +
      `<div class="segTabs"><button data-act="view-dir" class="${fsView === 'dir' ? 'on' : ''}">目录</button><button data-act="view-tree" class="${fsView === 'tree' ? 'on' : ''}">树</button></div>` +
      `<button data-act="toggle-sync" class="syncBtn${settings.syncCwd ? ' on' : ''}" title="图形文件管理器与终端工作目录双向同步">${icon('link', 13)}同步</button>` +
      `<button data-act="refresh" aria-label="刷新文件" title="刷新">${icon('refresh', 15)}</button>` +
      `<button data-act="mkdir" title="新建文件夹" aria-label="新建文件夹">${icon('folderPlus', 15)}</button>` +
      `<button class="primary" data-act="new">${icon('add', 15)}新建文件</button>` +
      `</div></div>` +
      htmlHead +
      bodyHtml
  } catch (err) {
    fail(err)
  }
}
async function navigateDir(path) {
  try {
    if (settings.syncCwd) {
      const res = await api('cd', { path })
      cwd = res.cwd
      currentDir = res.cwd
      updateTermCwd()
    } else {
      const res = await api('list', { path })
      currentDir = res.path
    }
    fsView = 'dir'
    await files()
  } catch (err) {
    fail(err)
  }
}
function newFolder() {
  ask(
    '新建文件夹',
    '当前目录：' + currentDir + '（支持相对路径、多级路径如 docs/notes）',
    '创建',
    async ({ path, parents }) => {
      try {
        const target = path.startsWith('/') ? path : joinPath(currentDir, path)
        await api('mkdir', { path: target, parents: Boolean(parents) })
        notify('已创建目录 ' + target)
        await poll()
        if (wins.has('files')) await files()
      } catch (err) {
        fail(err)
      }
    },
    false,
    field('目录名或路径', 'path', '', 'placeholder="docs"') +
      `<label class="checkRow"><input type="checkbox" name="parents" checked>自动创建不存在的上级目录（-p）</label>`,
  )
}
async function moveEntry(srcPath, type) {
  let dirs = ['/']
  try {
    const tree = await api('tree', { path: '/' })
    dirs = ['/', ...tree.nodes.filter((n) => n.type === 'dir').map((n) => n.path)]
  } catch {}
  const listId = 'move-dirs-' + Date.now()
  const datalist = `<datalist id="${listId}">${dirs.map((d) => `<option value="${escapeText(d)}"></option>`).join('')}</datalist>`
  ask(
    type === 'dir' ? '重命名或移动目录' : '重命名或移动文件',
    '源路径：' + srcPath + '。输入新路径或目标目录路径。',
    '确定',
    async ({ dst }) => {
      try {
        const target = dst.startsWith('/') ? dst : joinPath(parentDir(srcPath), dst)
        await api('move', { src: srcPath, dst: target })
        let movedOpened = ''
        if (opened === srcPath) {
          movedOpened = target
        } else if (type === 'dir' && opened.startsWith(srcPath + '/')) {
          movedOpened = target + opened.slice(srcPath.length)
        }
        if (movedOpened) {
          const st = await api('stat', { path: movedOpened }).catch(() => null)
          opened = st?.path || movedOpened
          editorBaseDir = parentDir(opened)
          if (st?.exists && st.type === 'file') originalVersion = st.version
          const input = $('#edit input')
          if (input) input.value = opened
          editorStatus()
        }
        notify('已移动至 ' + target)
        await poll()
        if (wins.has('files')) await files()
      } catch (err) {
        fail(err)
      }
    },
    false,
    field('目标路径', 'dst', srcPath, `list="${listId}" placeholder="/docs/new.txt"`) + datalist,
  )
}
function discardThen(fn) {
  if (!dirty) return fn()
  ask('放弃未保存的修改？', '打开其他文稿会丢失当前修改。', '继续', fn, true)
}
function resolveEditorPath(raw) {
  const value = raw.trim()
  if (!value) return ''
  if (value.startsWith('/')) return value
  return joinPath(editorBaseDir || currentDir || '/', value)
}
function editor(el) {
  el.querySelector('.sheet').innerHTML =
    '<div class="row"><input aria-label="文件路径" class="field" placeholder="文件名.txt 或 /目录/文件名.txt"><button class="primary" data-act="save">' +
    icon('save', 15) +
    '保存</button></div><div class="conflictBanner" hidden></div><textarea placeholder="在这里输入文字…" aria-label="文件内容" spellcheck="false"></textarea><small></small>'
  el.oninput = () => {
    dirty = true
    editorStatus()
  }
  opened = ''
  original = null
  originalVersion = null
  editorConflict = null
  editorBaseDir = currentDir
  editorStatus()
}
function editorStatus() {
  const win = wins.get('edit')
  if (!win) return
  const banner = $('#edit .conflictBanner')
  if (banner) {
    if (editorConflict === 'modified') {
      banner.hidden = false
      banner.className = 'conflictBanner'
      banner.innerHTML = `${icon('warn', 15)}<span>文件已在外部修改（例如终端命令）</span><span class="spacer"></span><button type="button" data-act="reload">重新载入</button>`
    } else if (editorConflict === 'deleted') {
      banner.hidden = false
      banner.className = 'conflictBanner deleted'
      banner.innerHTML = `${icon('warn', 15)}<span>该文件已在外部被删除，可另存为新文件</span>`
    } else {
      banner.hidden = true
      banner.innerHTML = ''
    }
  }
  const verText = originalVersion ? ` · v${originalVersion}` : ''
  $('#edit small').textContent =
    (dirty ? '未保存 · ' : '') +
    bytes($('#edit textarea').value) +
    ` / 4096 字节${verText} · 仅保存在本次虚拟机中`
}
async function checkEditorExternalChange() {
  if (!opened || !wins.has('edit')) return
  try {
    const st = await api('stat', { path: opened })
    if (!st.exists || st.type !== 'file') {
      if (editorConflict !== 'deleted') {
        editorConflict = 'deleted'
        dirty = true
        editorStatus()
        notify('打开的文件已在外部被删除')
      }
      return
    }
    if (originalVersion !== null && st.version !== originalVersion) {
      if (!dirty) {
        const res = await api('read', { path: opened })
        if (opened === res.path && !dirty) {
          original = res.text
          originalVersion = res.version
          editorConflict = null
          $('#edit textarea').value = res.text
          editorStatus()
          notify('文件已在外部更新，已自动同步')
        }
      } else if (editorConflict !== 'modified') {
        editorConflict = 'modified'
        editorStatus()
        notify('打开的文件已在外部被修改')
      }
    }
  } catch {}
}
function newFile() {
  discardThen(() => {
    show('edit')
    opened = ''
    original = null
    originalVersion = null
    editorConflict = null
    editorBaseDir = currentDir
    dirty = false
    $('#edit input').value = currentDir === '/' ? '' : currentDir + '/'
    $('#edit textarea').value = ''
    editorStatus()
    $('#edit input').focus()
  })
}
function openFile(path) {
  discardThen(async () => {
    try {
      const data = await api('read', { path })
      show('edit')
      opened = data.path
      original = data.text
      originalVersion = data.version
      editorConflict = null
      editorBaseDir = parentDir(data.path)
      dirty = false
      $('#edit input').value = data.path
      $('#edit textarea').value = data.text
      editorStatus()
    } catch (err) {
      fail(err)
    }
  })
}
async function reloadEditorFile() {
  if (!opened) return
  try {
    const data = await api('read', { path: opened })
    opened = data.path
    original = data.text
    originalVersion = data.version
    editorConflict = null
    dirty = false
    $('#edit input').value = data.path
    $('#edit textarea').value = data.text
    editorStatus()
    notify('已重新载入最新内容')
  } catch (err) {
    fail(err)
  }
}
async function saveFile() {
  if (!wins.has('edit')) return newFile()
  const rawName = $('#edit input').value
  const target = resolveEditorPath(rawName)
  const text = $('#edit textarea').value
  const el = wins.get('edit')
  try {
    const isSame = target === opened && editorConflict !== 'deleted'
    const res = await api('save', {
      path: target,
      text,
      original: isSame ? original : null,
      originalVersion: isSame ? originalVersion : null,
    })
    if (wins.get('edit') === el && resolveEditorPath($('#edit input').value) === target) {
      opened = res.path || target
      original = text
      originalVersion = res.version || null
      editorConflict = null
      editorBaseDir = parentDir(opened)
      dirty = $('#edit textarea').value !== text
      editorStatus()
    }
    notify('已保存到内存文件系统')
    await poll()
    if (wins.has('files')) await files()
  } catch (err) {
    fail(err)
  }
}
async function removeFile(path, type = 'file') {
  let recursive = false
  let title = type === 'dir' ? '删除目录？' : '删除文件？'
  let msg = '将从内存中删除「' + path + '」，此操作无法撤销。'
  if (type === 'dir') {
    try {
      const st = await api('stat', { path })
      if (st.exists && st.type === 'dir' && st.childCount > 0) {
        recursive = true
        title = '递归删除非空目录？'
        msg = `「${path}」包含 ${st.childCount} 项，确认后将删除该目录及其全部内容，此操作无法撤销。`
      }
    } catch {}
  }
  ask(
    title,
    msg,
    '删除',
    async () => {
      try {
        await api('remove', { path, type, recursive })
        if (opened === path || (recursive && opened.startsWith(path + '/'))) {
          opened = ''
          original = null
          originalVersion = null
          editorConflict = 'deleted'
          dirty = true
          editorStatus()
        }
        await poll()
        if (wins.has('files')) await files()
      } catch (err) {
        fail(err)
      }
    },
    true,
  )
}
function preferences() {
  const choice = (label, key, opts) =>
    `<div class="detail"><span>${label}</span><div class="row">${opts.map(([v, s]) => `<button data-set="${key}" data-value="${v}" class="${settings[key] === v ? 'chosen' : ''}">${s}</button>`).join('')}</div></div>`
  $('#settings .sheet').innerHTML =
    '<h2>外观与桌面</h2>' +
    choice('窗口外观', 'mode', [
      ['light', '浅色'],
      ['dark', '深色'],
    ]) +
    choice('山湖壁纸', 'scene', [
      ['dusk', '晚霞'],
      ['ice', '青岚'],
      ['night', '星夜'],
    ]) +
    choice('桌面时钟', 'clock', [
      [true, '显示'],
      [false, '隐藏'],
    ]) +
    choice('目录同步', 'syncCwd', [
      [true, '与终端同步'],
      [false, '独立浏览'],
    ]) +
    '<div class="detail"><span>窗口位置</span><button data-act="reset">恢复初始布局</button></div>'
}
function about() {
  $('#about .sheet').innerHTML =
    `<div class="mark">${logo()}</div><h2>miniEuler</h2><small>ARM64 · QEMU virt · Cortex-A53</small><p>UniProton 教学内核 · lab10<br>分层内存文件系统支持路径解析、目录操作<br>并与图形桌面及终端实时双向同步。<br>内存文件在虚拟机退出后清空。</p><button data-act="monitor" class="primary">查看系统监视器</button>`
}
work.addEventListener('click', (e) => {
  const b = e.target.closest('button')
  if (!b) return
  const { act, path, type, set, value, id } = b.dataset
  if (set) {
    settings[set] = set === 'clock' || set === 'syncCwd' ? value === 'true' : value
    applySettings()
    preferences()
    if (set === 'syncCwd' && settings.syncCwd) {
      currentDir = cwd
      if (wins.has('files')) files()
    }
  }
  if (['more', 'create', 'change', 'kill'].includes(act)) taskAction(act, Number(id))
  if (act === 'reset') reset()
  if (act === 'new') newFile()
  if (act === 'mkdir') newFolder()
  if (act === 'save') saveFile()
  if (act === 'reload') reloadEditorFile()
  if (act === 'open') openFile(path)
  if (act === 'cd') navigateDir(path)
  if (act === 'up') navigateDir(parentDir(currentDir))
  if (act === 'move') moveEntry(path, type)
  if (act === 'remove') removeFile(path, type)
  if (act === 'refresh') files()
  if (act === 'view-dir') {
    fsView = 'dir'
    files()
  }
  if (act === 'view-tree') {
    fsView = 'tree'
    files()
  }
  if (act === 'toggle-sync') {
    settings.syncCwd = !settings.syncCwd
    saveSettings()
    if (settings.syncCwd) {
      currentDir = cwd
      notify('已开启目录与终端双向同步')
    } else {
      notify('已切换为独立浏览模式')
    }
    files()
  }
  if (act === 'monitor') show('monitor')
})
document.addEventListener('pointerdown', (e) => {
  if (!menu.contains(e.target) && !menu.anchor?.contains(e.target)) hideMenu()
})
document.addEventListener('keydown', (e) => {
  if (dialog.open) return
  if (e.key === 'Escape') hideMenu()
  if ((e.metaKey || e.ctrlKey) && e.key.toLowerCase() === 's' && active === 'edit') {
    e.preventDefault()
    saveFile()
  }
  if (e.altKey && e.key === 'Enter') {
    e.preventDefault()
    fullscreen()
  }
})
let lastWidth = innerWidth
window.onresize = () => {
  hideMenu()
  if (
    innerWidth < 980 &&
    lastWidth >= 980 &&
    wins.has('monitor') &&
    active === 'term' &&
    !wins.get('monitor').hidden
  )
    minimize('term')
  lastWidth = innerWidth
  for (const el of wins.values()) layout(el)
}
window.onbeforeunload = (e) => {
  if (dirty) {
    e.preventDefault()
    e.returnValue = ''
  }
}
topbar()
applySettings()
reset()
poll()
setInterval(() => {
  if (!document.hidden && !dialog.open && !document.querySelector('#monitor button:active')) poll()
}, 1500)

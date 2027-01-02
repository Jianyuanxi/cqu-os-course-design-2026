const lines = {
  overview: 'M3 3h7v7H3z M14 3h7v7h-7z M3 14h7v7H3z M14 14h7v7h-7z',
  tasks: 'M3 5h18v14H3z M3 10h18 M9 10v9',
  cpu: 'M5 5h14v14H5z M9 9h6v6H9z M9 2v3m6-3v3m4 4h3m-3 6h3M9 19v3m6-3v3M2 9h3M2 15h3',
  ram: 'M2 6h20v11H2z M6 10v3m4-3v3m4-3v3m4-3v3M6 17v2m4-2v2m4-2v2m4-2v2',
  layers: 'M2 8l10-5 10 5-10 5z M2 12l10 5 10-5 M2 16l10 5 10-5',
  term: 'M4 5l7 7-7 7 M13 19h7',
  file: 'M5 2h9l5 5v15H5z M14 2v6h5 M9 12h6m-6 4h6',
  folder: 'M2 6a2 2 0 012-2h5l3 3h8a2 2 0 012 2v9a2 2 0 01-2 2H4a2 2 0 01-2-2z',
  monitor: 'M2 12h5l3-9 4 18 3-9h5',
  close: 'M6 6l12 12M6 18L18 6',
  add: 'M12 5v14M5 12h14',
  remove: 'M4 6h16M10 3h4M6 6l1 15h10l1-15M10 10v7m4-7v7',
  search: 'M17 10a7 7 0 11-14 0 7 7 0 1114 0m-2 5 6 6',
  settings:
    'M4 6h6m5 0h5M4 18h2m5 0h9M4 12h10m5 0h1 M15 6a2.5 2.5 0 11-5 0 2.5 2.5 0 015 0 M11 18a2.5 2.5 0 11-5 0 2.5 2.5 0 015 0 M19 12a2.5 2.5 0 11-5 0 2.5 2.5 0 015 0',
  expand: 'M3 9V3h6m6 0h6v6M3 15v6h6m6 0h6v-6',
  display: 'M2 4h20v14H2z M12 18v3m-4 0h8',
  info: 'M21 12a9 9 0 11-18 0 9 9 0 0118 0 M12 11v5m0-9v.5',
  edit: 'M4 16L17 3l4 4L8 20l-5 1z M14 6l4 4',
  save: 'M4 3h13l4 4v14H3V3z M7 3v6h9V3 M7 21v-8h10v8',
  refresh: 'M20 11a8 8 0 10-2 6M20 5v6h-6',
  right: 'M9 5l7 7-7 7',
  menu: 'M4 6h16M4 12h16M4 18h16',
  check: 'M4 12l5 5L20 6',
  down: 'M5 9l7 7 7-7',
  up: 'M12 19V5 M5 12l7-7 7 7',
  folderPlus: 'M2 6a2 2 0 012-2h5l3 3h8a2 2 0 012 2v9a2 2 0 01-2 2H4a2 2 0 01-2-2z M12 11v6 M9 14h6',
  move: 'M5 12h14 M13 6l6 6-6 6',
  link: 'M10 13a5 5 0 007.07 0l2.83-2.83a5 5 0 00-7.07-7.07L11 4.93 M14 11a5 5 0 00-7.07 0L4.1 13.83a5 5 0 007.07 7.07L13 19.07',
  warn: 'M12 3l9 16H3z M12 9v4 M12 16h.01',
  home: 'M3 11l9-8 9 8 M5 10v10h14V10',
  tree: 'M5 4v14h14 M5 10h6 M11 10v4h5 M5 18h4',
}
const icon = (id, size = 17) =>
  `<svg aria-hidden="true" width="${size}" height="${size}" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="1.8" stroke-linejoin="round" stroke-linecap="round"><path d="${lines[id]}"/></svg>`
const logo = (solid = false) =>
  `<svg viewBox="0 0 100 88" aria-hidden="true"><path fill="${solid ? 'currentColor' : '#65ddff'}" d="M2 75L32 18Q36 11 40 18L50 37 40 55 36 47 18 81H6Q0 81 2 75"/><path fill="${solid ? 'currentColor' : '#448bff'}" d="M27 81L64 8Q68 1 72 8L98 75Q100 81 94 81H80L66 38 45 81Z"/><path fill="${solid ? 'currentColor' : '#adebff'}" d="M53 81L65 57 73 81Z"/></svg>`
const apps = {
  launch: '启动台',
  files: '文件管理器',
  term: '终端',
  monitor: '系统监视器',
  edit: '文本编辑器',
  settings: '系统设置',
  about: '关于 miniEuler',
}
function badge(id) {
  const [a, b, body] = {
    launch: [
      '#f8fcff',
      '#becbe6',
      Array.from(
        { length: 9 },
        (_, i) =>
          `<rect x="${12 + (i % 3) * 14}" y="${12 + Math.floor(i / 3) * 14}" width="11" height="11" rx="3" fill="${['#e66e5f', '#f6b733', '#47bb85', '#42affe', '#6e77e5', '#ee7db0', '#9887ed', '#36c7bc', '#5490df'][i]}"/>`,
      ).join(''),
    ],
    files: [
      '#8fe2ff',
      '#167ce8',
      '<path fill="#0871d3" d="M7 17q0-4 4-4h14l6 6h22q4 0 4 4v22H7z"/><rect x="10" y="21" width="44" height="24" rx="3" fill="#fafaff"/><path fill="#97e2ff" d="M6 28q0-3 4-3h44q4 0 4 3l-2 20q0 4-5 4H13q-5 0-5-4z"/><path d="M25 31h14" stroke="white" stroke-width="3.5" stroke-linecap="round"/>',
    ],
    term: [
      '#475365',
      '#0b101e',
      '<rect x="6" y="7" width="52" height="50" rx="11" stroke="#b0bfd6" stroke-opacity=".5" fill="#0c1421"/><path d="M16 21l11 10-11 10m16 0h13" stroke="#fff" stroke-width="4.5" fill="none" stroke-linecap="round" stroke-linejoin="round"/>',
    ],
    monitor: [
      '#2b445b',
      '#132639',
      '<path stroke="#516275" stroke-width=".8" d="M12 12v40m10-40v40m10-40v40m10-40v40m10-40v40M9 16h46M9 27h46M9 38h46M9 49h46"/><path d="M6 35h12l5-12 7 22 8-33 6 23h14" stroke="#48efaa" stroke-width="3.5" fill="none" stroke-linejoin="round"/>',
    ],
    edit: [
      '#fff',
      '#e4eaff',
      '<path d="M3 18V15Q3 3 16 3H48Q61 3 61 16V18Z" fill="#ffbe32"/><path d="M10 27h43M10 36h36M10 45h31" stroke="#bfc6d3" stroke-width="2"/><g transform="rotate(38 43 38)"><rect x="38" y="13" width="10" height="39" rx="2" fill="#ea8844"/><path d="M38 52h10l-5 9z" fill="#845c45"/><path d="M43 20v31" stroke="#ffda68" stroke-width="5"/></g>',
    ],
    settings: [
      '#f5f8ff',
      '#aab9ce',
      `<g stroke="#465467" stroke-width="6">${Array.from({ length: 12 }, (_, i) => '<path d="M32 7v8" transform="rotate(' + i * 30 + ' 32 32)"/>').join('')}<circle cx="32" cy="32" r="17" stroke-width="9" fill="none"/></g><circle cx="32" cy="32" r="9" stroke="#6b7991" stroke-width="4" fill="#f1f4fa"/>`,
    ],
    about: ['#276dce', '#0c235c', ''],
  }[id]
  const uid = 'g' + ++badge.num
  return `<svg viewBox="0 0 64 64" aria-hidden="true"><defs><linearGradient id="${uid}" x2="0" y2="1"><stop stop-color="${a}"/><stop offset="1" stop-color="${b}"/></linearGradient></defs><rect x="2" y="2" width="60" height="60" rx="15" fill="url(#${uid})" stroke="#ffffff69" stroke-width="1.4"/>${id === 'about' ? '<g transform="translate(8 9) scale(.48)">' + logo().replace(/<\/?svg[^>]*>/g, '') + '</g>' : body}</svg>`
}
badge.num = 0

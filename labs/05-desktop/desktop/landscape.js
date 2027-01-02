// A seed-stable, locally rendered alpine lake. The same ridges are reflected in the water.
function paintScene(theme = 'dusk') {
  const canvas = document.querySelector('#scene'),
    g = canvas.getContext('2d')
  const scale = Math.min(2, devicePixelRatio || 1, 3000 / innerWidth)
  canvas.width = innerWidth * scale
  canvas.height = innerHeight * scale
  const w = canvas.width,
    h = canvas.height,
    land = h * 0.729
  let seed = 2369
  const r = () => (seed = (Math.imul(1664525, seed) + 1013904223) >>> 0) / 4294967296
  const colors = {
    dusk: [
      '#243885',
      '#5e70c6',
      '#bc99d6',
      '#fcacaa',
      '#ffcf9b',
      '#987cb6',
      '#7367ab',
      '#514e98',
      '#333c7a',
      '#1c3060',
      '#102344',
      '#101d37',
    ],
    ice: [
      '#104576',
      '#187cad',
      '#65c9d6',
      '#b4ece2',
      '#f9ecbb',
      '#81b6cb',
      '#5896bc',
      '#3d79a0',
      '#1d5c81',
      '#13405e',
      '#0c314d',
      '#092338',
    ],
    night: [
      '#050e2c',
      '#13245d',
      '#354589',
      '#5b68a2',
      '#a18dba',
      '#4a518d',
      '#354277',
      '#263363',
      '#1a254d',
      '#111b3e',
      '#0c1631',
      '#070d20',
    ],
  }[theme]
  const grad = (y, end, stops) => {
    const c = g.createLinearGradient(0, y, 0, end)
    stops.forEach(([at, color]) => c.addColorStop(at, color))
    return c
  }
  const polygon = (points, fill) => {
    g.beginPath()
    for (const [x, y] of points) g.lineTo(x, y)
    g.closePath()
    g.fillStyle = fill
    g.fill()
  }
  const circle = (x, y, r, c) => {
    g.beginPath()
    g.arc(x, y, r, 0, Math.PI * 2)
    g.fillStyle = c
    g.fill()
  }
  g.fillStyle = grad(0, land, [
    [0, colors[0]],
    [0.38, colors[1]],
    [0.63, colors[2]],
    [0.83, colors[3]],
    [1, colors[4]],
  ])
  g.fillRect(0, 0, w, h)
  for (let i = 0; i < 340; i++) {
    const y = r() * 0.49
    circle(w * r(), h * y, (r() ** 3 * 1.1 + 0.25) * scale, 'rgba(255,255,255,' + r() * (0.65 - y) + ')')
  }
  const sx = 0.647 * w,
    sy = 0.403 * h,
    R = 0.041 * h
  const glow = g.createRadialGradient(sx, sy, 0, sx, sy, 0.45 * h)
  glow.addColorStop(0, '#ffefbeaa')
  glow.addColorStop(0.35, '#ffbd9450')
  glow.addColorStop(1, '#ffab8500')
  if (theme !== 'night') {
    g.fillStyle = glow
    g.fillRect(0, 0, w, h)
  }
  circle(sx, sy, R, theme === 'night' ? '#e6f3ff' : '#fff6d7')
  for (let i = 0; i < 52; i++) {
    const x = r() * w,
      y = h * (0.33 + r() * 0.31),
      a = (0.015 + r() * 0.22) * w,
      b = (0.0006 + r() * 0.006) * h
    polygon(
      [
        [x - a, y],
        [x - a * 0.33, y - b],
        [x, y - b * 1.5],
        [x + a * 0.38, y - b * 0.44],
        [x + a, y],
        [x + a * 0.13, y + b * 0.36],
      ],
      '#ffede620',
    )
  }
  // Jagged silhouettes follow hand-placed summits, then a fractal subdivision.
  function ridge(points, rough) {
    const path = []
    function segment(x, y, u, v) {
      if (u - x < 2) {
        path.push([x, y])
        return
      }
      const t = 0.42 + r() * 0.16,
        m = x + (u - x) * t,
        n = y + (v - y) * t + (r() - 0.5) * rough * (u - x) ** 0.76
      segment(x, y, m, n)
      segment(m, n, u, v)
    }
    for (let j = 1; j < points.length; j++)
      segment(points[j - 1][0] * w, points[j - 1][1] * h, points[j][0] * w, points[j][1] * h)
    return path
  }
  function tree(x, y, s, c) {
    const p = [[x, y - s]]
    for (const side of [1, -1]) {
      const a = []
      for (let i = 1; i <= 11; i++) {
        let t = i / 12
        a.push(
          [x + side * s * t * (0.13 + r() * 0.12), y - s + s * t],
          [x + side * s * t * 0.055, y - s + s * (t - 0.025)],
        )
      }
      if (side < 0) a.reverse()
      p.push(...a)
    }
    polygon(p, c)
    g.fillStyle = c
    g.fillRect(x - s * 0.012, y - s * 0.2, s * 0.024, s * 0.24)
  }
  function layer(points, index, rough, trees = 0, bottom = land) {
    const path = ridge(points, rough),
      c = colors[index]
    polygon([...path, [path.at(-1)[0], bottom], [path[0][0], bottom]], c)
    if (trees)
      for (const [x, y] of path) if (y < bottom) tree(x, y, (0.14 + 0.86 * r() ** 2) * h * trees, c)
    return path
  }
  layer(
    [
      [0, 0.39],
      [0.16, 0.54],
      [0.29, 0.42],
      [0.42, 0.58],
      [0.57, 0.44],
      [0.63, 0.56],
      [0.69, 0.523],
      [0.74, 0.574],
      [0.85, 0.46],
      [0.94, 0.52],
      [1, 0.42],
    ],
    5,
    0.57,
  )
  const peak = layer(
    [
      [0, 0.37],
      [0.12, 0.475],
      [0.27, 0.39],
      [0.36, 0.57],
      [0.51, 0.45],
      [0.57, 0.514],
      [0.635, 0.49],
      [0.71, 0.607],
      [0.79, 0.54],
      [0.824, 0.487],
      [0.848, 0.494],
      [0.905, 0.365],
      [0.938, 0.423],
      [0.952, 0.418],
      [1, 0.5],
    ],
    6,
    0.52,
  )
  for (let i = 2; i < peak.length; i++) {
    const [x, y] = peak[i]
    if (y > h * 0.51) continue
    const t = (0.52 * h - y) * (0.24 + r() * 0.19)
    polygon([peak[i - 2], [x, y], [x - t * 0.94, y + t], [x - t * 0.42, y + t * 0.32]], '#ffdfce23')
  }
  layer(
    [
      [0, 0.43],
      [0.095, 0.48],
      [0.214, 0.52],
      [0.34, 0.624],
      [0.48, 0.537],
      [0.56, 0.56],
      [0.69, 0.667],
      [0.81, 0.588],
      [0.91, 0.545],
      [1, 0.41],
    ],
    7,
    0.38,
  )
  layer(
    [
      [0, 0.45],
      [0.145, 0.55],
      [0.365, 0.7],
      [0.485, 0.615],
      [0.615, 0.686],
      [0.715, 0.695],
      [0.83, 0.645],
      [0.93, 0.562],
      [1, 0.533],
    ],
    8,
    0.23,
    0.009,
  )
  const fog = grad(h * 0.59, land, [
    [0, '#ffd5c000'],
    [1, '#ffd4cd65'],
  ])
  g.fillStyle = fog
  g.fillRect(0, h * 0.59, w, land - h * 0.59)
  layer(
    [
      [0, 0.506],
      [0.12, 0.598],
      [0.21, 0.61],
      [0.332, 0.68],
      [0.55, 0.73],
    ],
    9,
    0.19,
    0.025,
  )
  layer(
    [
      [0.65, 0.73],
      [0.776, 0.699],
      [0.885, 0.682],
      [0.975, 0.603],
      [1, 0.596],
    ],
    9,
    0.17,
    0.028,
  )
  g.save()
  g.beginPath()
  g.rect(0, land, w, h - land)
  g.clip()
  g.translate(0, land * 2)
  g.scale(1, -1)
  g.drawImage(canvas, 0, 0)
  g.restore()
  g.fillStyle = grad(land, h, [
    [0, '#dfacdc3e'],
    [0.55, colors[7] + '9e'],
    [1, colors[9]],
  ])
  g.fillRect(0, land, w, h - land)
  for (let i = 0; i < 2100; i++) {
    const y = land + r() * (h - land)
    g.fillStyle = i % 3 ? '#ffede427' : '#222c6628'
    g.fillRect(r() * w, y, r() * 0.06 * w, scale * r())
  }
  layer(
    [
      [0, 0.57],
      [0.08, 0.68],
      [0.17, 0.74],
      [0.25, 0.774],
      [0.39, 0.801],
    ],
    10,
    0.19,
    0.055,
    0.801 * h,
  )
  layer(
    [
      [0.655, 0.826],
      [0.74, 0.795],
      [0.821, 0.753],
      [0.937, 0.7],
      [1, 0.653],
    ],
    10,
    0.21,
    0.065,
    0.826 * h,
  )
  layer(
    [
      [0, 0.668],
      [0.095, 0.812],
      [0.216, 0.907],
      [0.355, 0.974],
      [0.52, 1.03],
      [0.626, 0.964],
      [0.72, 0.927],
      [0.83, 0.892],
      [0.93, 0.772],
      [1, 0.73],
    ],
    11,
    0.25,
    0.08,
    h * 1.05,
  )
  for (let i = 0; i < 70; i++) {
    const d = r() ** 1.9 * 0.3
    tree(
      (i % 2 ? d : 1 - d) * w,
      h * (0.82 + d + 0.21 * r()),
      h * (0.4 - d) * (0.34 + r() * 0.63),
      colors[11],
    )
  }
}
let sceneTimer
addEventListener('resize', () => {
  clearTimeout(sceneTimer)
  sceneTimer = setTimeout(() => paintScene(document.body.dataset.scene), 120)
})

from pathlib import Path
p=Path('Compare.html')
s=p.read_text()
s=s.replace('<button id="wipe"','<button id="pair" aria-pressed="false">Рядом</button>\n      <button id="wipe"')
s=s.replace('</style>','.frame.pair{aspect-ratio:32/9}.frame.pair .layer{width:50%}.frame.pair .right{left:50%}.preview:has(.pair){max-width:100%} @media(max-width:720px){.frame.pair{aspect-ratio:8/9}.frame.pair .layer{width:100%;height:50%}.frame.pair .right{top:50%;left:0}}\n</style>')
s=s.replace('<label for="time">Кадр','<select id="speed" aria-label="Скорость воспроизведения"><option value="1">1×</option><option value="0.5">½×</option><option value="0.25">¼×</option></select><label for="time">Кадр')
s=s.replace('1000 / 24;', "1000 / (24 * Number(byId('speed').value));")
s=s.replace('let wipe = true,','let pair = false, wipe = true,')
s=s.replace("    const still = !animated();","""    const still = !animated();
    byId('pair').setAttribute('aria-pressed',pair);
    frame.classList.toggle('pair',pair);""")
s=s.replace("hidden = !wipe &&", "hidden = !pair && !wipe &&").replace("byId('wipe').onclick = () => { wipe = true;", """byId('pair').onclick = () => { pair = true; wipe = false; showRight = false; updateView(); };
  byId('wipe').onclick = () => { pair = false; wipe = true;""").replace('showRight = wipe || !showRight;', 'pair = false; showRight = wipe || !showRight;')
s=s.replace("else if (zoom) zoomOrigin = x + '% ' + y + '%';","""else if (zoom) {
      const stacked = pair && window.matchMedia('(max-width:720px)').matches;
      zoomOrigin = (pair && !stacked ? (2*x)%100 : x) + '% ' + (stacked ? (2*y)%100 : y) + '%';
    }""")
s=s.replace('статич','статич')
p.write_text(s,encoding='utf8')

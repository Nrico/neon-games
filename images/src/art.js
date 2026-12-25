// Drawings for the README. The board is drawn to scale (units: 0.1 mm) from
// the maker's dimension sheet: 25.4 x 34.3 mm.
const INK = '#1b1033', FONT = "font-family=\"'Avenir Next','Segoe UI',system-ui,sans-serif\"";
const text = (x, y, s, size = 20, o = '') => `<text x="${x}" y="${y}" font-size="${size}" fill="${INK}" ${FONT} ${o}>${s}</text>`;
const shot = k => `../../installer/src/screens/${k}.png`;

function board({ screen = null, off = false } = {}) {
  const L = ['EN', '42', '41', '40', '39', '38', '37', '3V'], R = ['43', '44', '11', '12', '13', '14', 'G', '5V'];
  const cl = ['#e4572e', '', '', '#d6246e', '#173a8f', '#2a8f3c', '', '#d92b2b'], cr = ['#6b1a1a', '#4a2f9c', '#e0b020', '#169a7a', '', '', '#111', '#d92b2b'];
  let s = `<path d="M82 343 v7 h90 v-7z" fill="#a9adb5"/><rect x="8" y="290" width="14" height="30" rx="2" fill="#444"/>
  <path d="M40 0H214A40 40 0 0 1 254 40V333A10 10 0 0 1 244 343H29A10 10 0 0 1 19 333V276L0 267V40A40 40 0 0 1 40 0Z" fill="#fbfbfe" stroke="#b8b4c9" stroke-width="2"/>
  <circle cx="25" cy="33" r="10" fill="#d9d3ec" stroke="#d9a520" stroke-width="2"/><circle cx="229" cy="33" r="10" fill="#d9d3ec" stroke="#d9a520" stroke-width="2"/>
  <rect x="183" y="9" width="18" height="16" rx="2" fill="#fff" stroke="#8a8799" stroke-width="2"/><circle cx="192" cy="17" r="5" fill="#ff2bd6"/>`;
  L.forEach((t, i) => { const y = 77 + i * 25.4; if (cl[i]) s += `<rect x="2" y="${y - 9}" width="21" height="18" fill="${cl[i]}"/>`; s += `<circle cx="12.7" cy="${y}" r="7" fill="#fff" stroke="#d9a520" stroke-width="4"/>`; s += `<text x="24" y="${y + 3.5}" font-size="9" fill="${INK}" ${FONT}>${t}</text>`; });
  R.forEach((t, i) => { const y = 77 + i * 25.4; if (cr[i]) s += `<rect x="231" y="${y - 9}" width="21" height="18" fill="${cr[i]}"/>`; s += `<circle cx="241.3" cy="${y}" r="7" fill="#fff" stroke="#d9a520" stroke-width="4"/>`; s += `<text x="230" y="${y + 3.5}" font-size="9" text-anchor="end" fill="${INK}" ${FONT}>${t}</text>`; });
  s += `<rect x="40" y="55" width="174" height="202" rx="3" fill="#15131c"/><rect x="66" y="46" width="112" height="16" fill="#b5842a"/>
  <rect x="51" y="98" width="152" height="152" fill="#000"/>`;
  if (screen) s += `<image href="${shot(screen)}" x="51" y="98" width="152" height="152" style="image-rendering:pixelated"/>`;
  const key = (x, c, pts) => `<path d="${pts}" fill="${c}"/><rect x="${x - 13}" y="288" width="26" height="36" rx="2" fill="#c9cbd2" stroke="#8b8e98" stroke-width="1.5"/><circle cx="${x}" cy="306" r="9" fill="#33343b"/>`;
  s += key(54, '#173a8f', 'M34 306 46 276H70V336H46Z') + key(127, '#ee5a3a', 'M103 276H151V336H103Z') + key(200, '#22706f', 'M220 306 208 276H184V336H208Z');
  return s;
}
const svg = (w, h, body, bg = '#f1effa') => `<svg xmlns="http://www.w3.org/2000/svg" width="${w}" height="${h}" viewBox="0 0 ${w} ${h}"><rect width="${w}" height="${h}" fill="${bg}"/>${body}</svg>`;
const call = (x1, y1, x2, y2) => `<path d="M${x1} ${y1}H${x2}" stroke="${INK}" stroke-width="2"/><circle cx="${x2}" cy="${y2}" r="5" fill="${INK}"/>`;
const label = (x, y, head, sub, end) => text(x, y, head, 23, `font-weight="700" ${end ? 'text-anchor="end"' : ''}`) + [].concat(sub).map((t, i) => text(x, y + 26 + i * 23, t, 18, end ? 'text-anchor="end"' : '')).join('');

const laptop = (x, y, k, inner) => `<g transform="translate(${x} ${y}) scale(${k})"><rect width="560" height="360" rx="18" fill="#2a2438"/><rect x="16" y="16" width="528" height="322" fill="#f1effa"/>${inner}<path d="M-50 360H610L580 390H-20Z" fill="#c5c1d4"/><path d="M230 360h100v9h-100z" fill="#a29db8"/></g>`;
const mini = sel => {   // the installer page, simplified
  const c = [['#3a12a0', 'run', '#00f0ff', 'ARCADE'], ['#ff6f5e', 'drive', '#fff4bf', 'MIAMI'], ['#08213f', 'lander', '#b9ff45', 'SPACE']], w = [0, 1, 2].map(i => i === sel ? 228 : 150);
  let x = 16, s = '';
  c.forEach(([bg, img, col, n], i) => { const z = i === sel ? 124 : 92; s += `<rect x="${x}" y="16" width="${w[i]}" height="262" fill="${bg}"/><text x="${x + w[i] / 2}" y="60" text-anchor="middle" font-size="${i === sel ? 30 : 22}" font-weight="800" fill="${col}" ${FONT}>${n}</text><rect x="${x + w[i] / 2 - z / 2 - 9}" y="86" width="${z + 18}" height="${z + 40}" rx="8" fill="#120a26"/><image href="${shot(img)}" x="${x + w[i] / 2 - z / 2}" y="95" width="${z}" height="${z}" style="image-rendering:pixelated"/>`; x += w[i]; });
  return s + `<rect x="16" y="278" width="528" height="6" fill="${c[sel][0]}"/><rect x="382" y="293" width="146" height="34" rx="6" fill="${c[sel][0]}"/><text x="455" y="316" text-anchor="middle" font-size="17" font-weight="700" fill="#fff" ${FONT}>Install</text>`;
};

const PICS = {
  board: [1200, 760, () => `<g transform="translate(389 52) scale(1.66)">${board({ screen: 'lander' })}</g>`
    + call(350, 270, 462, 270) + label(340, 264, 'Screen', ['0.85 inch, 128 × 128 pixels'], 1)
    + `<path d="M478 560V640H350" fill="none" stroke="${INK}" stroke-width="2"/><circle cx="478" cy="560" r="5" fill="${INK}"/>` + label(340, 634, 'L button', ['Left, previous game'], 1)
    + call(350, 540, 409, 540) + label(340, 534, 'Reset', ['On the left edge'], 1)
    + `<path d="M600 560V718H350" fill="none" stroke="${INK}" stroke-width="2"/><circle cx="600" cy="560" r="5" fill="${INK}"/>` + label(340, 712, 'OK button', ['Start, jump, fire'], 1)
    + call(850, 80, 708, 80) + label(860, 74, 'RGB light', ['Flashes along with the games'])
    + call(850, 180, 790, 180) + label(860, 174, 'Pins', ['Not needed for the games'])
    + call(850, 560, 721, 560) + label(860, 554, 'R button', ['Right, next game'])
    + `<path d="M850 680H640V630" fill="none" stroke="${INK}" stroke-width="2"/><circle cx="640" cy="630" r="5" fill="${INK}"/>` + label(860, 674, 'USB-C port', ['Behind the OK button, facing down'])],
  step1: [900, 560, () => laptop(56, 70, .82, mini(0)) + `<path d="M560 370C650 380 650 520 725 520C755 520 758 500 758 470" fill="none" stroke="#3a12a0" stroke-width="9" stroke-linecap="round"/><rect x="528" y="358" width="34" height="20" rx="4" fill="#6d6880"/><rect x="742" y="436" width="32" height="42" rx="5" fill="#6d6880"/><g transform="translate(650 140) scale(.85)">${board()}</g>`],
  step2: [900, 560, () => laptop(140, 60, 1.1, mini(2)) + `<path d="M672 402l0 46 11-10 8 19 9-4-8-18 15-1z" fill="#fff" stroke="${INK}" stroke-width="3" stroke-linejoin="round"/>`],
  step3: [900, 560, () => `<rect x="150" y="70" width="600" height="420" rx="16" fill="#fff" stroke="#cfc7e6" stroke-width="2"/>` + text(190, 124, 'This page wants to connect to a serial port', 24, 'font-weight="600"')
    + `<rect x="190" y="160" width="520" height="200" rx="8" fill="#f7f6fb" stroke="#d9d3ec"/><rect x="190" y="160" width="520" height="62" rx="8" fill="#dcd2fb"/>` + text(214, 199, 'USB JTAG/serial debug unit', 22, 'font-weight="600"')
    + `<rect x="394" y="406" width="140" height="50" rx="25" fill="#fff" stroke="#b8b4c9" stroke-width="2"/>` + text(464, 438, 'Cancel', 20, 'text-anchor="middle"') + `<rect x="556" y="406" width="154" height="50" rx="25" fill="#3a12a0"/><text x="633" y="438" text-anchor="middle" font-size="20" font-weight="600" fill="#fff" ${FONT}>Connect</text>`],
  step4: [900, 560, () => [['run', '#3a12a0'], ['drive', '#ff6f5e'], ['hopper', '#08213f']].map(([k, c], i) => `<rect x="${i * 300}" width="300" height="560" fill="${c}"/><g transform="translate(${i * 300 + 23} 106) scale(1)">${board({ screen: k })}</g>`).join('')],
};
const n = new URLSearchParams(location.search).get('p');
document.body.innerHTML = svg(PICS[n][0], PICS[n][1], PICS[n][2]());

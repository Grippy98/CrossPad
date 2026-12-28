import React, { memo, useId } from 'react'
import { physical } from './pads.js'

// Front elevation of the Switch 2 Pro Controller. The input mask follows
// nintendo_input.h: south, east, west, north are B, A, Y, X on this pad.
const orange = '#f45b20'
const mirror = 'translate(975 0) scale(-1 1)'
const upperEdge = 'M144 252 C212 202 300 194 487.5 194 S763 202 831 252'
const handles = upperEdge + `
  C861 275 872 355 890 446 C910 567 928 646 926 695
  C926 759 894 797 843 800 C793 805 765 739 726 660
  C708 623 704 618 670 618 H305
  C271 618 267 623 249 660 C210 739 182 805 132 800
  C81 797 49 759 49 695 C47 646 65 567 85 446
  C103 355 114 275 144 252 Z`
const panelCurve = ` C859 363 850 439 762 549
  C737 582 723 595.5 670 595.5 H305
  C252 595.5 238 582 213 549 C125 439 116 363 144 252`
const panel = upperEdge + panelCurve + ' Z'
const underside = 'M163 793 C221 748 234 622 284 619 H691 C741 622 754 748 812 793'
const shoulder = 'M144 253 C164 186 228 159 308 160 C325 160 342 169 365 196 C252 201 192 217 144 253 Z'
const shoulderTop = 'M149 245 C173 188 232 162 307 163 Q336 164 357 191'
const cross = `M-14 -66 H14 Q20 -66 20 -60 V-24 Q20 -20 24 -20
  H60 Q66 -20 66 -14 V14 Q66 20 60 20 H24 Q20 20 20 24
  V60 Q20 66 14 66 H-14 Q-20 66 -20 60 V24 Q-20 20 -24 20
  H-60 Q-66 20 -66 14 V-14 Q-66 -20 -60 -20 H-24 Q-20 -20 -20 -24
  V-60 Q-20 -66 -14 -66 Z`

const keys = [
  [715, 426.6, 'M-6.6 11 V-11 H.6 C8.6 -11 8.8 -.6 .8 -.6 H-6.6 M.8 -.6 C10.6 -.6 10.4 11 1.2 11 H-6.6'],
  [786, 364.9, 'M-9.8 11 L-.6 -11 H.6 L9.8 11 M-6 3 H6'],
  [644, 364.9, 'M-8.6 -11 L0 .9 L8.6 -11 M0 .9 V11'],
  [715, 303.5, 'M-8 -11 L8 11 M8 -11 L-8 11'],
]

// The edge of the overmold, the top of the stick, and the lettering catch
// light differently. Keep the static finishes out of the input update path.
const gradients = {
  handle: ['#18191b', '#212325', '#1c1e1f', '#1b1c1e', '#1d1e20', '#242628', '#414549'],
  button: ['#62676a', '#565a5e', '#44484b', '#383c40', '#292b2e'],
  sunken: ['#14171a', '#0a0c0d', '#4b4e50'],
  logo: ['#4a4f53', '#202428', '#090a0e', '#090a0c'],
  stickSeat: ['#404449', '#2c3033', '#111316', '#252729'],
  stickRim: ['#b1b7bd', '#777a7f', '#4c5053', '#2c3034', '#909396'],
  rib: ['#989da1', '#515459', '#303539', '#242629', '#17191c'],
  thumb: ['#575c5f', '#494d51', '#3e4245', '#33373a', '#292b2e'],
  pressed: ['#ff8753', orange, '#d43d09'],
  keyEdge: ['#7a7e80', '#16191b', '#17191b', '#0e1012', '#050506'],
  chat: ['#484c50', '#36393b', '#282a2e', '#202224'],
}

const Finish = memo(function Finish({ id }) {
  return <defs>
    {Object.entries(gradients).map(([name, colors]) =>
      <linearGradient key={name} id={id + name} x1="0" y1="0" x2="0" y2="1">
        {colors.map((fill, i) => <stop key={i} offset={i / (colors.length - 1)} stopColor={fill} />)}
      </linearGradient>)}
    <linearGradient id={id + 'face'} x1="0" x2="0" y1="0" y2="1">
      <stop stopColor="#646a70" />
      <stop offset=".026" stopColor="#93999d" />
      <stop offset=".08" stopColor="#747a7f" />
      <stop offset=".16" stopColor="#55595d" />
      <stop offset=".31" stopColor="#43464a" />
      <stop offset=".64" stopColor="#292c2f" />
      <stop offset=".93" stopColor="#202224" />
      <stop offset="1" stopColor="#191b1d" />
    </linearGradient>
    <linearGradient id={id + 'shoulder'} x1="0" x2="0" y1="0" y2="1">
      <stop stopColor="#dddedf" /><stop offset=".48" stopColor="#d7d9db" />
      <stop offset=".84" stopColor="#bfc1c5" /><stop offset="1" stopColor="#999da0" />
    </linearGradient>
    <linearGradient id={id + 'dpad'} x1="0" x2="0" y1="0" y2="1">
      <stop stopColor="#424649" /><stop offset=".08" stopColor="#24282a" />
      <stop offset=".38" stopColor="#252728" /><stop offset=".60" stopColor="#3c3f42" />
      <stop offset=".94" stopColor="#393d41" /><stop offset="1" stopColor="#151719" />
    </linearGradient>
    <radialGradient id={id + 'grip'}>
      <stop stopColor="#6b7076" stopOpacity=".88" />
      <stop offset=".55" stopColor="#474d52" stopOpacity=".58" />
      <stop offset="1" stopColor="#1e2022" stopOpacity="0" />
    </radialGradient>
    <radialGradient id={id + 'shoulderLight'}>
      <stop stopColor="#c7cbd0" stopOpacity=".37" />
      <stop offset="1" stopColor="#c7cbd0" stopOpacity="0" />
    </radialGradient>
    <radialGradient id={id + 'motor'}>
      <stop stopColor="#ff9659" /><stop offset=".46" stopColor={orange} />
      <stop offset="1" stopColor={orange} stopOpacity="0" />
    </radialGradient>
    <radialGradient id={id + 'well'}>
      <stop offset=".72" stopOpacity=".58" /><stop offset=".9" stopOpacity=".25" />
      <stop offset="1" stopOpacity="0" />
    </radialGradient>
    <filter id={id + 'soft'} x="-35%" y="-35%" width="170%" height="170%">
      <feGaussianBlur stdDeviation="3.5" />
    </filter>
    <filter id={id + 'noise'} x="0" y="0" width="100%" height="100%" colorInterpolationFilters="sRGB">
      <feTurbulence type="fractalNoise" baseFrequency=".77" numOctaves="3" stitchTiles="stitch" />
      <feColorMatrix type="saturate" values="0" />
    </filter>
    <pattern id={id + 'grain'} width="72" height="72" patternUnits="userSpaceOnUse">
      <rect width="72" height="72" filter={'url(#' + id + 'noise)'} />
    </pattern>
    <clipPath id={id + 'handles'}><path d={handles} /></clipPath>
    <clipPath id={id + 'panel'}><path d={panel} /></clipPath>
  </defs>
})

const Body = memo(function Body({ id, grip }) {
  const fill = name => 'url(#' + id + name + ')'
  return <g pointerEvents="none">
    <path d={handles} fill={fill('handle')} stroke="#121416" strokeWidth="1.6" />
    <g clipPath={fill('handles')}>
      <path d={underside} fill="none" stroke="#8a8e92" strokeWidth="26" opacity=".095" filter={fill('soft')} />
      <path d={underside} fill="none" stroke="#a3a7aa" strokeWidth="9" opacity=".19" filter={fill('soft')} />
      {[0, 1].map(side => <g key={side} transform={side ? mirror : undefined}>
        <ellipse cx="151" cy="333" rx="96" ry="419" transform="rotate(5 151 333)" fill={fill('grip')} filter={fill('soft')} />
        {grip === side && <ellipse cx="121" cy="671" rx="152" ry="205" fill={fill('motor')} />}
      </g>)}
      <path d={handles} fill={fill('grain')} opacity=".042" />
    </g>
    <path d={panel} fill={fill('face')} />
    <g clipPath={fill('panel')}>
      {[0, 1].map(side => <g key={side} transform={side ? mirror : undefined}>
        <ellipse cx="147" cy="253" rx="221" ry="225" fill={fill('shoulderLight')} />
        <ellipse cx="235" cy="213" rx="194" ry="72" fill={fill('shoulderLight')} opacity=".62" />
      </g>)}
      <path d={upperEdge} fill="none" stroke="#171a1f" strokeWidth="14" filter={fill('soft')} opacity=".72" />
      <path d={upperEdge} fill="none" stroke="#fff" strokeWidth="7" transform="translate(0 13)" filter={fill('soft')} opacity=".18" />
      <path d={panel} fill={fill('grain')} opacity=".155" />
    </g>
    <path d={'M831 252' + panelCurve} fill="none" stroke="#0c0e10" strokeWidth="1.4" />
    <path d={upperEdge} fill="none" stroke="#282c30" strokeWidth="1.25" />

    {/* The two halves of the recessed console mark and its low-contrast wordmark. */}
    <g fill={fill('logo')}>
      <path fillRule="evenodd" d="M429 240 Q429 223 446 223 H459 V285 H446 Q429 285 429 268 Z M434 240 V268 Q434 280 446 280 H454 V228 H446 Q434 228 434 240 Z" />
      <circle cx="444" cy="242" r="5.8" fill="#313539" />
      <path fillRule="evenodd" d="M464 223 H473 Q490 223 490 240 V268 Q490 285 473 285 H464 Z M470.7 257 A5.8 5.8 0 1 0 482.3 257 A5.8 5.8 0 1 0 470.7 257 Z" />
      <path d="M497 234 Q507 222 522 222 C544 222 553 244 536 260 L524 271 H546 V285 H500 V274 L526 250 C537 239 522 228 506 244 Z" />
    </g>
    <g textAnchor="middle" fontFamily="Arial, Helvetica, sans-serif" fontWeight="900" fill="#0c0e10">
      <text x="488" y="306.6" fontSize="13.2" textLength="109" lengthAdjust="spacingAndGlyphs" letterSpacing="4.1">NINTENDO</text>
      <text x="488" y="328" fontSize="23.5" textLength="109" lengthAdjust="spacingAndGlyphs" stroke="#0c0e10" strokeWidth=".9">SWITCH</text>
    </g>
  </g>
})

const clamp = value => Math.min(1, Math.max(-1, Number(value) || 0))

export default function Pro({ buttons = 0, axes = [], triggers = [], motor = -1, selected, onSelect }) {
  const id = 'pro' + useId().replace(/[^A-Za-z0-9_-]/g, '') + '-'
  const fill = name => 'url(#' + id + name + ')'
  const lit = i => i >= 0 && (selected === i || Boolean(buttons & (1 << i)))
  const control = i => onSelect && i >= 0 ? {
    role: 'button', tabIndex: 0, 'aria-label': physical[1][i], 'aria-pressed': selected === i,
    style: { cursor: 'pointer' },
    onClick: () => onSelect(i),
    onKeyDown: event => {
      if (event.key === ' ' || event.key === 'Enter') {
        event.preventDefault()
        if (!event.repeat) onSelect(i)
      }
    },
  } : {}

  const bumper = side => {
    const amount = motor === 2 + side ? 1 : Math.max(0, clamp(triggers?.[side]))
    const held = lit(4 + side)
    const x = side ? 716 : 259
    return <g fontFamily="Arial, sans-serif" fontSize="26" fontWeight="700" textAnchor="middle">
      <g pointerEvents="none">
        <path transform={side ? mirror : undefined} d="M187 177 Q194 125 219 115 Q249 104 286 103 Q305 103 312 118 L323 152 Q246 147 187 177 Z"
          fill={fill(amount ? 'pressed' : 'button')} stroke="#121314" strokeWidth="2.4" />
        <text x={x} y="140" fill="white" transform={'rotate(' + (side ? 6 : -6) + ' ' + x + ' 140)'}>{side ? 'ZR' : 'ZL'}</text>
      </g>
      <g {...control(4 + side)}>
        <g transform={side ? mirror : undefined}>
          <path d={shoulder} fill={fill(held ? 'pressed' : 'shoulder')} stroke="#84888a" strokeWidth="1.2" />
          <path d={shoulderTop} fill="none" stroke="white" strokeWidth="1.6" opacity=".45" />
        </g>
        <text x={x} y="194" transform={'rotate(' + (side ? 9 : -9) + ' ' + x + ' 194)'} fill={held ? 'white' : '#292b2f'}>{side ? 'R' : 'L'}</text>
      </g>
    </g>
  }

  const stick = side => {
    const i = side + 8
    const x = clamp(axes?.[side * 2]), y = -clamp(axes?.[side * 2 + 1])
    const travel = 21 / Math.max(1, Math.hypot(x, y))
    return <g transform={side ? 'translate(593.8 489.6)' : 'translate(249.6 365)'} {...control(i)}>
      <circle r="88" cy="7" fill={fill('well')} />
      <path d="M-81 -3 A81 81 0 0 1 81 -3" fill="none" stroke={side ? '#b4bbc0' : '#959a9e'}
        strokeWidth="9" opacity=".43" filter={fill('soft')} />
      <circle r="75.3" fill={fill('stickSeat')} stroke="#606469" strokeWidth="1" strokeOpacity=".32" />
      <circle r="74" fill={fill('grain')} opacity=".1" />
      <circle r="60.2" fill="#111416" stroke="#090b0e" />
      <circle r="55" fill={fill('stickRim')} stroke="#282c2e" strokeWidth="1.2" />
      <circle r="53.2" fill={fill('stickRim')} />
      <circle r="50" fill="#16171a" />
      <g transform={'translate(' + x * travel + ' ' + y * travel + ')'}>
        <circle cy="4" r="51.7" fill="#000" opacity=".36" filter={fill('soft')} />
        <circle r="50.6" fill={fill('rib')} stroke={lit(i) ? orange : '#111416'} strokeWidth={lit(i) ? 3.5 : 1.5} />
        {[49, 46.7, 44.4, 42.1, 39.8].map(r =>
          <circle key={r} r={r} fill="none" stroke="#0f1013" strokeOpacity=".38" strokeWidth="1" />)}
        <circle r="38" fill="#0c0e11" stroke={fill('sunken')} strokeWidth="2.1" />
        <circle r="36.4" cy=".9" fill={fill(lit(i) ? 'pressed' : 'thumb')} />
        <circle r="36.2" cy=".9" fill={fill('grain')} opacity=".052" />
      </g>
    </g>
  }

  const dpad = <g transform="translate(359.5 488.8)">
    <path d={cross} fill="#050607" stroke="#050607" strokeLinejoin="round" strokeWidth="11.5" />
    <path d={cross} fill={fill('dpad')} stroke={fill('keyEdge')} strokeWidth="2" />
    {[0, 180, -90, 90].map((angle, d) => {
      const i = 10 + d
      return <g key={d} transform={'rotate(' + angle + ')'} {...control(i)}>
        <path d="M-20 -59 Q-20 -65 -14 -65 H14 Q20 -65 20 -59 V-20 L0 0 L-20 -20 Z"
          fill={orange} fillOpacity={lit(i) ? 1 : 0} pointerEvents="all" />
        <path d="M-19 -58 Q-19 -64 -14 -64 H14 Q19 -64 19 -58 V-24" fill="none"
          stroke="#fff" strokeOpacity={d === 0 ? '.24' : '.065'} strokeWidth="3" />
        <path d="M-5 -39 L0 -48 L5 -39 Z" fill={lit(i) ? 'white' : '#a2a6a8'} stroke="#0f1216" strokeWidth=".7" strokeLinejoin="round" />
      </g>
    })}
    <path d="M-62 -17 H-24 Q-17 -17 -17 -24 V-59 H17 V-24 Q17 -17 24 -17 H62" fill="none"
      stroke="#fff" strokeWidth="3.6" strokeOpacity=".22" filter={fill('soft')} pointerEvents="none" />
  </g>

  // C has a physical cap but no logical button in the current input report.
  const small = (i, x, y, r, icon) => {
    const square = i === 15 || i === -1
    const rect = { x: -r, y: -r, width: 2*r, height: 2*r, rx: square ? 5 : r }
    return <g transform={'translate(' + x + ' ' + y + ')'} {...control(i)}>
      <rect {...rect} transform="translate(0 2)" fill="#050607" opacity=".56" filter={fill('soft')} />
      <rect {...rect} transform="translate(0 1)" fill="#08090b" stroke="#85888a" strokeWidth="1.4" strokeOpacity=".6" />
      <rect {...rect} fill={fill(lit(i) ? 'pressed' : i === -1 ? 'chat' : 'button')} stroke="#0b0c0d" strokeWidth="2.3" />
      <rect {...rect} transform="scale(.87)" fill="none" stroke="#fff" strokeOpacity=".085" />
      <g color={lit(i) ? '#fff' : '#0b0d10'} fill="currentColor">{icon}</g>
    </g>
  }

  return <svg className="controller" viewBox="44 96 887 708" xmlns="http://www.w3.org/2000/svg"
    role={onSelect ? 'group' : 'img'} aria-label={onSelect ? 'Select a Switch 2 Pro Controller button' : 'Switch 2 Pro Controller inputs'}
    style={{ userSelect: 'none' }}>
    <Finish id={id} />
    <path d="M333 202 L339 189 Q487.5 184 636 189 L642 202 Z" fill={fill('shoulder')} stroke="#c1c3c6" />
    {bumper(0)}
    {bumper(1)}
    <Body id={id} grip={motor < 2 ? motor : -1} />
    {stick(0)}
    {stick(1)}
    {dpad}
    {keys.map(([x, y, glyph], i) =>
      <g key={i} transform={'translate(' + x + ' ' + y + ')'} {...control(i)}>
        <circle r="35.6" cy="4" fill="#040507" opacity=".7" filter={fill('soft')} />
        <circle r="35.6" fill="#080a0b" stroke="#85888a" strokeWidth="1" strokeOpacity=".54" />
        <circle r="33.5" fill={fill(lit(i) ? 'pressed' : 'button')} stroke="#131619" strokeWidth="1" />
        <path d="M-29 -15 A32.8 32.8 0 0 1 29 -15" fill="none" stroke="#fff" strokeOpacity=".24" strokeWidth="1.1" />
        <path d={glyph} fill="none" stroke={lit(i) ? '#fff' : '#c8ccd0'} strokeWidth="2.3" strokeLinejoin="round" />
      </g>)}
    {small(6, 381.6, 295.9, 20.9, <rect x="-10" y="-2" width="20" height="4" />)}
    {small(7, 593.4, 295.9, 20.9, <path d="M-10 -2 H-2 V-10 H2 V-2 H10 V2 H2 V10 H-2 V2 H-10 Z" />)}
    {small(15, 434.2, 364.6, 18.4, <circle r="12.8" stroke={fill('sunken')} strokeWidth="1.4" fill="currentColor" fillOpacity=".17" />)}
    {small(14, 540.9, 365, 22.6, <path fillRule="evenodd" d="M-13 -2 L0 -14 L13 -2 H10 V10 H-10 V-2 Z M-4 -2 V4 H4 V-2 Z" />)}
    {small(-1, 487.5, 555.5, 18.5, <path d="M6 -5 A8.3 8.3 0 1 0 6 5" fill="none" stroke="currentColor" strokeWidth="4" />)}
  </svg>
}

import React, { memo, useId } from 'react'
import { physical } from './pads.js'

// Draw in the upright orientation. Reflect only the housing, since the two
// button layouts and the SL/SR positions differ. The solo view rotates the
// entire instrument, including the legends on the buttons.
const shell = 'M280 22 Q280 17 275 17 C89 17 5 107 5 284 V646 C5 831 93 916 274 916 Q280 916 280 910 Z'
const shoulder = 'M2 215 C14 77 107 13 248 9 L251 25 C112 34 38 93 11 222 Z'
const trigger = 'M33 119 C70 35 142 3 234 1 L236 12 C150 17 75 48 33 119 Z'
const colors = {
  blue: ['#99efff', '#63cdef', '#48b7de', '#1886a7'],
  coral: ['#ffb8a1', '#ff8973', '#ff705c', '#bb4231'],
  edge: ['#86898d', '#505357', '#292b2e', '#151619'],
  plastic: ['#42454a', '#393c40', '#303237', '#25272b'],
  bezel: ['#0f1012', '#0b0c0e', '#515457'],
  key: ['#595c60', '#404347', '#383b3f', '#25272b'],
  ring: ['#676a6d', '#44484b', '#313438', '#151618'],
  groove: ['#111215', '#212326', '#57595d'],
  pressed: ['#ff9463', '#ff6b31', '#f45b20', '#c6380b'],
}

const Paints = memo(function Paints({ id }) {
  return (
    <defs>
      {Object.entries(colors).map(([name, stops]) => (
        <linearGradient key={name} id={id + name} x1="0" x2=".12" y1="0" y2="1">
          {stops.map((color, i) => <stop key={color} offset={i / (stops.length - 1)} stopColor={color} />)}
        </linearGradient>
      ))}
      <linearGradient id={id + 'rail'} x1="0" x2="0" y1="0" y2="1">
        <stop stopColor="white" stopOpacity=".59" />
        <stop offset=".04" stopColor="white" stopOpacity="0" />
        <stop offset=".96" stopOpacity="0" />
        <stop offset="1" stopOpacity=".4" />
      </linearGradient>
      <linearGradient id={id + 'sheen'}>
        <stop stopColor="#d3dce5" stopOpacity=".4" />
        <stop offset=".13" stopColor="#bfc9d0" stopOpacity=".15" />
        <stop offset=".34" stopColor="white" stopOpacity="0" />
        <stop offset=".92" stopOpacity="0" />
        <stop offset="1" stopOpacity=".18" />
      </linearGradient>
      <radialGradient id={id + 'cap'} cx=".29" cy=".08" r=".96">
        <stop stopColor="#4f5255" />
        <stop offset=".5" stopColor="#373a3d" />
        <stop offset=".96" stopColor="#222426" />
        <stop offset="1" stopColor="#18191b" />
      </radialGradient>
      <radialGradient id={id + 'shadow'}>
        <stop offset=".62" stopOpacity=".62" />
        <stop offset="1" stopOpacity="0" />
      </radialGradient>
      <pattern id={id + 'grain'} patternUnits="userSpaceOnUse" width="7" height="7">
        <path d="M0 1h1v1H0zM4 3h1v1H4zM1 6h1v1H1z" fill="white" opacity=".1" />
        <path d="M3 0h1v1H3zM1 4h1v1H1zM6 5h1v1H6z" opacity=".23" />
      </pattern>
    </defs>
  )
})

function clamp(value, min = -1) {
  return Math.max(min, Math.min(1, Number(value) || 0))
}

function Half({ id, side, pad, active, paired, selected, onSelect }) {
  const left = side === 2
  const paint = name => 'url(#' + id + name + ')'
  const tint = paint(left ? 'blue' : 'coral')
  const x = distance => left ? distance : 332 - distance
  const lit = i => (active && selected === i) || Boolean(pad.buttons & (1 << i))
  const control = i => active && onSelect ? {
    role: 'button', tabIndex: 0, 'aria-label': physical[side][i], 'aria-pressed': selected === i,
    style: { cursor: 'pointer' },
    onClick: () => onSelect(i),
    onKeyDown: e => {
      if (e.key === ' ' || e.key === 'Enter') {
        e.preventDefault()
        if (!e.repeat) onSelect(i)
      }
    },
  } : {}

  // The firmware presents each half as a separate sideways gamepad, using
  // LX/LY and L3 on both. Undo that rotation before placing the cap.
  const ax = clamp(pad.axes?.[0]), ay = clamp(pad.axes?.[1])
  const travel = (left ? 1 : -1) * 23 / Math.max(1, Math.hypot(ax, ay))
  const stick = (
    <g transform={'translate(' + x(148) + ' ' + (left ? 241 : 475) + ')'} {...control(8)}>
      <ellipse rx="102" ry="100" cy="11" fill={paint('shadow')} />
      <circle r="78" fill="#121316" stroke="#18191a" strokeWidth="2" />
      <circle r="76" fill={tint} />
      <circle r="69" fill={paint('bezel')} />
      <g transform={'translate(' + ay * travel + ' ' + ax * travel + ')'}>
        <circle r="68" cy="3" fill="#0c0d0e" />
        <circle r="68" fill={paint('ring')} stroke="#18191b" strokeWidth="2" />
        <circle r="65" fill="none" stroke="#fff" strokeOpacity=".12" strokeWidth="2" />
        <circle r="51" fill={paint('groove')} stroke="#242527" strokeWidth="2" />
        {[0, 90, 180, 270].map(deg => (
          <g key={deg} transform={'rotate(' + deg + ')'}>
            <path d="M2 -60V-48" stroke="#93969a" strokeOpacity=".42" strokeWidth="2" />
            <path d="M0 -60V-48" stroke="#141518" strokeWidth="3" strokeLinecap="round" />
          </g>
        ))}
        <circle r="45" fill={paint(lit(8) ? 'pressed' : 'cap')} stroke="#141518" strokeWidth="2" />
        <circle r="44" fill={paint('grain')} opacity=".56" />
      </g>
    </g>
  )

  // Clockwise, starting at the physical top of each upright face cluster.
  const face = (left ? [2, 3, 1, 0] : [1, 0, 2, 3]).map((i, direction) => {
    const cx = x(148) + [0, 67, 0, -67][direction]
    const cy = (left ? 475 : 241) + [-65, 0, 65, 0][direction]
    return (
      <g key={i} transform={'translate(' + cx + ' ' + cy + ')'} {...control(i)}>
        <circle r="46" cy="6" fill={paint('shadow')} />
        <circle r="36" fill={paint('bezel')} />
        <circle r="32.5" fill={paint(lit(i) ? 'pressed' : 'key')} stroke="#131416" strokeWidth="2" />
        <path d="M-28 -9 A30 30 0 0 1 26 -14" fill="none" stroke="white" strokeOpacity=".17" strokeWidth="2" />
        {left ? (
          <path d="M0 -13 L13 9 H-13Z" transform={'rotate(' + direction * 90 + ')'} fill={lit(i) ? 'white' : '#121316'} />
        ) : (
          <text y="15" fontSize="42" fontWeight="400" textAnchor="middle" fontFamily="Arial, sans-serif"
            fill={lit(i) ? 'white' : '#c9cbd0'}>{physical[side][i]}</text>
        )}
      </g>
    )
  })

  const rail = (i, y) => (
    <g transform={'translate(' + x(305) + ' ' + y + ') rotate(' + (left ? 90 : -90) + ')'} {...control(i)}>
      <rect x="-83" y="-26" width="166" height="52" rx="12" fill="#12191d" fillOpacity=".35" />
      <rect x="-80" y="-23" width="160" height="46" rx="10" fill={lit(i) ? paint('pressed') : tint}
        stroke={lit(i) ? 'white' : '#192a31'} strokeOpacity={lit(i) ? 1 : .6} strokeWidth="2" />
      <path d="M-74 -18H74" stroke="white" strokeOpacity=".42" strokeWidth="2" />
      <text y="10" textAnchor="middle" fontSize="29" fontWeight="600" fontFamily="Arial, sans-serif"
        fill={lit(i) ? 'white' : '#14191e'} fillOpacity={lit(i) ? 1 : .72}>{physical[side][i]}</text>
    </g>
  )

  const sign = left ? 6 : 7
  const square = { x: -25, y: -25, width: 50, height: 50, rx: 6, stroke: '#121315', strokeWidth: 2.5 }
  return (
    <g opacity={active ? 1 : .82} pointerEvents={active ? undefined : 'none'}>
      <g transform={left ? undefined : 'translate(332 0) scale(-1 1)'} pointerEvents="none">
        <path d={trigger} fill={paint('edge')} stroke="#121315" strokeWidth="3" />
        <path d={trigger} fill={paint('pressed')} opacity={clamp(pad.triggers?.[1], 0)} />
        <path d={shoulder} fill={paint('edge')} stroke="#121315" strokeWidth="3" />
        <path d={shoulder} fill={paint('pressed')} opacity={clamp(pad.triggers?.[0], 0)} />
        <rect x="267" y="63" width="63" height="809" rx="9" fill={tint} stroke="#23272c" strokeWidth="2" />
        <rect x="267" y="63" width="63" height="809" rx="9" fill={paint('rail')} />
        <path d="M329 71V862" stroke="white" strokeOpacity=".35" strokeWidth="2" />
        {[0, 1, 2, 3].map(n => (
          <rect key={n} x="299" y={414 + n * 32} width="12" height="12" rx="2"
            fill={n === 0 && active ? '#bafc78' : '#465058'} stroke="#1b2329" strokeOpacity=".5" strokeWidth="1.5" />
        ))}
        <path d={shell} fill={paint('plastic')} stroke="#111317" strokeWidth="3" />
        <path d={shell} fill={paint('sheen')} />
        <path d={shell} fill={paint('grain')} />
        <path d="M6 314 C6 119 93 21 275 21 V903 L273 23 C95 23 9 126 6 314" fill="white" opacity=".24" />
        <path d="M6 579 V647 C6 836 109 914 274 914 V907 C110 907 12 832 10 647 Q10 604 6 579" fill="#121316" opacity=".53" />
        <path d="M281 64 V870" stroke="#161718" strokeWidth="4" opacity=".4" />
      </g>
      {rail(4, left ? 235 : 698)}
      {rail(5, left ? 698 : 235)}
      {stick}
      {face}
      <g transform={'translate(' + x(231) + ' 112)'} {...control(sign)}>
        <circle r="40" fill="transparent" />
        <path d={left ? 'M-24 -7H24V7H-24Z' : 'M-24 -7H-7V-24H7V-7H24V7H7V24H-7V7H-24Z'}
          fill={paint(lit(sign) ? 'pressed' : 'key')} stroke="#101114" strokeWidth="3" strokeLinejoin="round" />
        <path d={left ? 'M-21 -4H21' : 'M-21 -4H-5V-21H4'} fill="none" stroke="white" strokeOpacity=".25" strokeWidth="2" />
      </g>
      <g transform={'translate(' + x(206) + ' 639)'}>
        {left ? (
          <g {...control(15)}>
            <circle r="38" fill="transparent" />
            <rect {...square} fill={paint(lit(15) ? 'pressed' : 'key')} />
            <circle r="16" fill={lit(15) ? 'white' : '#282a2d'} stroke="#16171a" strokeWidth="2" />
            <path d="M-16 5A17 17 0 0 0 16 5" fill="none" stroke="white" strokeOpacity=".2" strokeWidth="2" />
          </g>
        ) : (
          <>
            <g {...control(14)}>
              <circle r="38" fill="transparent" />
              <circle r="31" fill={paint(lit(14) ? 'pressed' : 'key')} stroke="#121315" strokeWidth="3" />
              <path d="M0 -17L18 0H13V14H-13V0H-18Z M-6 -1V8H6V-1Z" fillRule="evenodd"
                fill={lit(14) ? 'white' : '#0d0f12'} />
            </g>
            <g transform="translate(0 94)" pointerEvents="none">
              <rect {...square} fill={paint('key')} />
              <path d="M9 -9A12.5 12.5 0 1 0 9 9" stroke="#101114" fill="none" strokeWidth="6" />
            </g>
          </>
        )}
      </g>
      {paired && active && <rect x="105" y="946" width="122" height="10" rx="5" fill="#f45b20" />}
    </g>
  )
}

export default function JoyCon({ side, buttons = 0, axes = [], triggers = [], selected, onSelect, other }) {
  const id = 'joy' + useId().replace(/[^A-Za-z0-9_-]/g, '') + '-'
  const paired = Boolean(other)
  const hand = side === 2 ? 'left' : 'right'
  return (
    <svg className="controller" xmlns="http://www.w3.org/2000/svg"
      viewBox={paired ? '-8 -8 792 972' : '-8 -8 936 348'} style={{ userSelect: 'none' }}
      role={onSelect ? 'group' : 'img'} aria-label={paired ? 'Two Joy-Con 2 players, ' + hand + ' selected' : 'Joy-Con 2, ' + hand + ' sideways'}>
      <Paints id={id} />
      {(paired ? [2, 3] : [side]).map(kind => {
        const active = kind === side
        const position = paired ? (kind === 2 ? undefined : 'translate(444 0)')
          : (kind === 2 ? 'translate(0 332) rotate(-90)' : 'translate(920 0) rotate(90)')
        return (
          <g key={kind} transform={position}>
            <Half id={id} side={kind} pad={active ? { buttons, axes, triggers } : other} paired={paired}
              active={active} selected={selected} onSelect={onSelect} />
          </g>
        )
      })}
    </svg>
  )
}

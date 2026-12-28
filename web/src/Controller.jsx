import React, { memo, useId } from 'react'

const orange = '#f45b20'
const labels = [
  'A', 'B', 'X', 'Y', 'Left bumper', 'Right bumper', 'View', 'Menu',
  'Left stick', 'Right stick', 'D-pad up', 'D-pad down', 'D-pad left',
  'D-pad right', 'Guide', 'Share',
]

// Coordinates in the drawing are shared by the shell, controls and hit areas.
const shell = `M 239 396
  C 247 371 268 365 284 357 C 312 345 364 336 397 335
  C 411 334 416 343 424 346.5 L 577 346.5
  C 584 343 588 334 602 335 C 645 336 702 349 730 364
  Q 750 374 759 396 C 782 423 807 499 819 543
  C 839 610 852 672 852.5 704 C 855 770 830 801 800 814
  Q 786 820 773 813 C 746 801 704 735 667 698
  Q 649 678 622 678 H 367 Q 343 678 325 696
  C 294 728 249 795 221 810 Q 207 819 193 814
  C 159 802 135 763 139.5 699 C 143 643 163 581 180 531
  C 196 482 221 416 239 396 Z`

const leftSeam = 'M 182 524 C 194 567 247 607 272 643 Q 292 671 296 707'
const rightSeam = 'M 814 524 C 804 565 750 609 724 644 Q 703 671 696 707'
const leftGrip = leftSeam + ' L 220 817 L 115 817 V 526 Z'
const rightGrip = rightSeam + ' L 779 822 H 872 V 526 Z'
const rim = `M 201 816 C 216 815 231 772 296 707 C 322 681 336 669 366 669
  H 624 C 656 669 669 682 696 707 C 751 765 773 812 786 816
  L 765 824 L 625 702 H 361 L 230 824 Z`
const trigger = 'M281 318 C282 291 287 274 303 269 C319 264 341 261 355 262 Q370 263 373 277 L378 302 Q321 300 281 318 Z'
const shoulder = 'M 269 365 C 281 326 289 320 313 315 C 331 311 350 309 364 309 C 382 309 388 319 400 336 Q 322 340 269 365 Z'

const letters = [
  'M -12.5 12 L -3 -13 H 3 L 12.5 12 H 6.4 L 4.6 6.5 H -4.6 L -6.4 12 Z M -3.1 2 H 3.1 L 0 -7 Z',
  'M -9 -13 H 1 Q 10 -13 10 -6 Q 10 -1.8 5.8 -.6 Q 11 .6 11 5.4 Q 11 13 1 13 H -9 Z M -3.5 -8.4 V -2.6 H .4 Q 4.2 -2.6 4.2 -5.6 Q 4.2 -8.4 .1 -8.4 Z M -3.5 1.8 V 8.4 H 1.2 Q 5.2 8.4 5.2 5.1 Q 5.2 1.8 1.2 1.8 Z',
  'M -12.4 -13 H -5.4 L 0 -4.7 L 5.4 -13 H 12 L 3.4 -.6 L 12.5 12.5 H 5.5 L -.2 3.5 L -6 12.5 H -12.6 L -3.6 -.6 Z',
  'M -11.8 -13 H -5.5 L .1 -2.5 L 5.8 -13 H 11.8 L 3 2.6 V 13 H -2.9 V 2.6 Z',
]

const fills = {
  shell: ['#efeff1', '#e6e7e9', '#e0e1e4', '#d3d4d6'],
  edge: ['#fcfcfd', '#e6e7e9', '#c9cacc'],
  rim: ['#cfd0d2', '#b5b6b9'],
  shoulder: ['#606060', '#4b4b4b', '#292929'],
  shoulderPress: ['#ff8652', orange, '#d33e0c'],
  bezel: ['#f7f7f8', '#dedfe1', '#c9cacc'],
  function: ['#f9f9fa', '#e1e2e4', '#cfd0d2'],
  seat: ['#4a4a4a', '#121213', '#050505'],
  stick: ['#555', '#363637', '#242425'],
  collar: ['#272727', '#444', '#505051'],
  pad: ['#303030', '#252525', '#343435'],
  facet: ['#414142', '#525253'],
  center: ['#424242', '#4b4b4c'],
}

const Fills = memo(function Fills({ id }) {
  return (
    <defs>
      {Object.entries(fills).map(([key, colors]) => (
        <linearGradient key={key} id={id + key} x1="0" y1="0" x2="0" y2="1">
          {colors.map((color, i) => <stop key={i} offset={i / (colors.length - 1)} stopColor={color} />)}
        </linearGradient>
      ))}
      <radialGradient id={id + 'grip'} cx=".47" cy=".39" r=".63">
        <stop stopColor="#f0f1f3" />
        <stop offset=".65" stopColor="#e2e3e6" />
        <stop offset=".9" stopColor="#cdced1" />
        <stop offset="1" stopColor="#afb0b3" />
      </radialGradient>
      <radialGradient id={id + 'motor'} cx=".45" cy=".4" r=".62">
        <stop stopColor="#ffd8c5" />
        <stop offset=".78" stopColor={orange} />
        <stop offset="1" stopColor="#c73d08" />
      </radialGradient>
      <radialGradient id={id + 'shading'} cx=".5" cy=".42" r=".57">
        <stop offset=".68" stopColor="#fff" stopOpacity="0" />
        <stop offset="1" stopColor="#646569" stopOpacity=".15" />
      </radialGradient>
      <radialGradient id={id + 'cap'} cx=".55" cy=".95" r="1">
        <stop stopColor="#616162" />
        <stop offset="1" stopColor="#323232" />
      </radialGradient>
      <radialGradient id={id + 'face'} cx=".4" cy=".28" r=".8">
        <stop stopColor="#414141" />
        <stop offset=".7" stopColor="#353536" />
        <stop offset="1" stopColor="#222" />
      </radialGradient>
      <pattern id={id + 'grain'} width="3" height="3" patternUnits="userSpaceOnUse">
        <path d="M0 0h1v1H0zM2 2h1v1H2z" fill="#393b3e" opacity=".032" />
        <path d="M1 1h1v1H1z" fill="white" opacity=".13" />
      </pattern>
      <clipPath id={id + 'bodyClip'}><path d={shell} /></clipPath>
      <clipPath id={id + 'triggerClip'}><path d={trigger} /></clipPath>
    </defs>
  )
})

function bounded(value, low = -1) {
  return Math.max(low, Math.min(1, Number(value) || 0))
}

export default function Controller({
  buttons = 0, axes = [], triggers = [], motor = -1, selected, onSelect,
}) {
  const id = 'pad' + useId().replace(/[^A-Za-z0-9_-]/g, '') + '-'
  const paint = name => 'url(#' + id + name + ')'
  const lit = i => selected === i || Boolean(buttons & (1 << i))
  const control = i => onSelect ? {
    role: 'button', tabIndex: 0, 'aria-label': labels[i], 'aria-pressed': selected === i,
    style: { cursor: 'pointer' },
    onClick: () => onSelect(i),
    onKeyDown: e => {
      if (e.key === 'Enter' || e.key === ' ') {
        e.preventDefault()
        if (!e.repeat) onSelect(i)
      }
    },
  } : {}

  const bumper = side => {
    const i = 4 + side
    const squeeze = bounded(triggers?.[side], 0)
    const amount = motor === 2 + side ? 1 : squeeze
    return (
      <g fontFamily="Arial, Helvetica, sans-serif" fontSize="22" fontWeight="900"
          stroke="white" strokeWidth=".5" textAnchor="middle" fill="white">
        <g pointerEvents="none" aria-label={side ? 'Right trigger' : 'Left trigger'}>
          <g transform={side ? 'translate(1000 0) scale(-1 1)' : undefined}>
            <path d={trigger} fill={paint('shoulder')} stroke="#161619" strokeWidth="2.6" />
            <path d="M286 300 Q290 277 306 273 Q329 266 353 266 Q366 266 369 279"
              fill="none" stroke="#fff" strokeOpacity=".32" strokeWidth="1.5" />
            {amount > 0 && <g clipPath={paint('triggerClip')} stroke="none">
              <rect x="280" y="260" width="101" height="61" fill={orange} opacity=".38" />
              <rect x="280" y={307 - 47 * amount} width="101" height="60" fill={orange} />
            </g>}
          </g>
          <text x={side ? 670 : 330} y="292" transform={side ? 'rotate(5 670 292)' : 'rotate(-5 330 292)'}>
            {side ? 'RT' : 'LT'}
          </text>
        </g>
        <g {...control(i)}>
          <g transform={side ? 'translate(1000 0) scale(-1 1)' : undefined}>
            <path d={shoulder} fill={paint(lit(i) ? 'shoulderPress' : 'shoulder')} stroke="#090909" strokeWidth="2.6" />
            <path d="M276 350 Q284 325 309 319 Q338 312 364 312 Q379 312 387 324" fill="none" stroke="#fff" strokeOpacity=".23" strokeWidth="1.5" />
          </g>
          <text x={side ? 666 : 336} y="336" transform={side ? 'rotate(3 666 336)' : 'rotate(-3 336 336)'}>
            {side ? 'RB' : 'LB'}
          </text>
        </g>
      </g>
    )
  }

  const stick = side => {
    const i = 8 + side
    const x = bounded(axes?.[side * 2]), y = -bounded(axes?.[side * 2 + 1])
    const travel = 16 / Math.max(1, Math.hypot(x, y))
    return (
      <g transform={side ? 'translate(592.5 591.5)' : 'translate(314.3 469)'} {...control(i)}>
        <ellipse cx="-2" cy="3.2" rx="71.2" ry="69" fill="#000" opacity=".14" />
        <ellipse rx="66.4" ry="65.6" fill={paint('bezel')} stroke="#747577" strokeWidth="1.5" />
        <ellipse rx="64.8" ry="64.1" fill="none" stroke="#fff" strokeOpacity=".66" />
        <circle r="55.3" fill={paint('seat')} stroke="#070707" strokeWidth="2" />
        <g transform={'translate(' + x * travel + ' ' + y * travel + ')'}>
          <circle r="49.1" cy="1" fill="#111" />
          <circle r="49.1" cy="-1" fill={paint('stick')} stroke={lit(i) ? orange : '#111'} strokeWidth={lit(i) ? 3.5 : 1.8} />
          <circle r="46" cy="-1" fill="none" stroke="#111" strokeOpacity=".24" strokeDasharray=".65 1.5" strokeWidth="3.5" />
          <circle r="42.3" cy="-1.7" fill="none" stroke="#777" strokeOpacity=".38" strokeWidth=".9" />
          <circle r="38.6" cy="-2" fill={paint('collar')} stroke="#131313" strokeWidth="1.8" />
          <circle r="34" cy="-2" fill="none" stroke="#666" strokeOpacity=".36" />
          <circle r="30.3" cy="-2" fill={lit(i) ? orange : paint('cap')} stroke="#111" strokeWidth="1.4" />
          <circle r="29" cy="-2" fill="none" stroke="#fff" strokeOpacity=".09" />
        </g>
      </g>
    )
  }

  const face = (i, x, y) => (
    <g transform={'translate(' + x + ' ' + y + ')'} {...control(i)}>
      <circle r="25.4" fill={lit(i) ? orange : paint('face')} stroke="#0a0a0a" strokeWidth="2" />
      <circle r="23.5" fill="none" stroke="#fff" strokeOpacity=".08" />
      <path d={letters[i]} fillRule="evenodd" fill="#fff" />
    </g>
  )

  const system = (i, x, y, icon) => {
    const half = i === 15 ? 24.8 : 22
    const height = i === 15 ? 16.6 : 21
    const shape = { x: -half, y: -height, width: half * 2, height: height * 2, rx: height }
    return (
      <g transform={'translate(' + x + ' ' + y + ')'} {...control(i)}>
        <rect {...shape} transform="translate(0 2.7)" fill="#222" opacity=".13" />
        <rect {...shape} fill={lit(i) ? orange : paint('function')} stroke="#171717" strokeWidth="1.65" />
        <rect {...shape} transform="scale(.91 .88)" fill="none" stroke="#fff" strokeOpacity=".62" />
        <path d={icon} stroke={lit(i) ? '#fff' : '#0f0f10'} strokeWidth="2.15" strokeLinejoin="round" fill="none" />
      </g>
    )
  }

  return (
    <svg className="controller" viewBox="136 255 720 565" xmlns="http://www.w3.org/2000/svg"
      role={onSelect ? 'group' : 'img'} aria-label={onSelect ? 'Select a gamepad button' : 'Gamepad input display'}
      style={{ userSelect: 'none' }}>
      <Fills id={id} />
      {bumper(0)}
      {bumper(1)}
      <g pointerEvents="none">
        <path d={shell} fill={paint('shell')} />
        <g clipPath={paint('bodyClip')}>
          <path d={shell} fill={paint('shading')} />
          <path d="M 231 403 Q 252 371 315 359 Q 343 352 367 360 C 393 368 418 377 424 347 H 577 C 582 376 608 367 633 360 C 676 348 735 374 765 404 V 307 H 231 Z" fill={paint('edge')} />
          <path d={leftGrip} fill={paint(motor === 0 ? 'motor' : 'grip')} />
          <path d={rightGrip} fill={paint(motor === 1 ? 'motor' : 'grip')} />
          <path d={rim} fill={paint('rim')} />
          <g strokeLinejoin="round" strokeWidth="1.45" fill="none">
            {['#fff', '#656669'].map((stroke, i) => (
              <g key={stroke} stroke={stroke} transform={i ? undefined : 'translate(0 1.7)'}>
                <path d="M238 397 C265 366 331 348 367 359 C390 366 418 378 424 346 M577 346 C582 376 605 368 633 359 C672 348 738 372 759 397" />
                <path d={leftSeam} />
                <path d={rightSeam} />
                <path d={rim} />
              </g>
            ))}
          </g>
          <path d={shell} fill={paint('grain')} />
        </g>
        <path d={shell} fill="none" stroke="#121213" strokeWidth="2.25" />
      </g>

      {stick(0)}
      {stick(1)}

      <g transform="translate(407 592.4)">
        <circle r="65.2" fill="#eee" stroke="#fff" strokeOpacity=".65" />
        <circle r="64" fill={paint('facet')} stroke="#0d0d0d" strokeWidth="2.1" />
        <circle r="62" fill="none" stroke="#777" strokeOpacity=".7" strokeWidth="1.2" />
        <rect x="-20" y="-20" width="40" height="40" fill={paint('center')} />
        {[0, 180, -90, 90].map((angle, direction) => {
          const i = 10 + direction
          return (
            <g key={i} transform={'rotate(' + angle + ')'} {...control(i)}>
              <path d="M-45 -45 A64 64 0 0 1 45 -45 L0 0 Z" fill="transparent" />
              <path d="M-20 -19.5 V-59.7 Q0 -66.1 20 -59.7 V-19.5" fill={lit(i) ? orange : paint('pad')} stroke="#101010" strokeWidth="1.7" />
              <path d="M-18 -56.6 Q0 -62 18 -56.6" fill="none" stroke="#fff" strokeOpacity={direction === 0 ? '.23' : '.08'} strokeWidth="2" />
              <path d="M-58 -18 H-21" fill="none" stroke="#111" strokeOpacity=".38" strokeWidth="1" />
            </g>
          )
        })}
      </g>

      <g transform="translate(500.8 399.9)" {...control(14)}>
        <circle r="27.6" fill={lit(14) ? orange : paint('face')} stroke="#111" strokeWidth="1.8" />
        <path d="M-15.8 -22.1 Q-10.3 -24.7 0 -17.1 Q10 -24.8 15.8 -22.1 L18.9 -19.3 Q14.2 -19.6 6.4 -11.7 Q22 5.3 21.5 16.2 L19.3 18.6 Q14.7 6.6 0 -5.9 Q-14.3 6 -19.4 18.6 L-21.6 16.1 Q-21.8 5.4 -6.4 -11.7 Q-14.3 -19.7 -18.9 -19.3 Z" fill="white" />
      </g>
      {system(6, 450.3, 464.3, 'M-6 2 H-9 V-7 H3 V-4 M-3 -2 H9 V7 H-3 Z')}
      {system(7, 551, 464.3, 'M-9 -6 H9 M-9 0 H9 M-9 6 H9')}
      {system(15, 500.7, 508.4, 'M-9 -1 V6 H9 V-1 M0 2 V-9 M-4 -5 L0 -9 L4 -5')}
      {face(0, 690, 516.8)}
      {face(1, 739.2, 468)}
      {face(2, 641, 468)}
      {face(3, 690, 418.8)}
    </svg>
  )
}

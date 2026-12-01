# Calculator for Drawdy

Do math right on your board. Type a calculation that ends with `=` in any text, sticky note or shape label. The answer shows up in grey. Press **Tab** to keep it.

![Typing three series on a board. Each answer appears in grey after the = and is kept with Tab: 28, 127 and 2.](media/series.gif)

If you don't want the answer, keep typing and it goes away.

## Getting started

1. Install **Calculator** from Drawdy's extensions.
2. Click any text on your board, or add a sticky note, and type `12 * 4 =`.
3. Press **Tab**. `48` is added after the `=`.

To see what it can do, click the calculator button in the dock. It opens a panel of examples, from simple to advanced. Hover over a button to preview the example with its answer. Click it to add the example to the middle of your board, ready to accept with **Tab**.

![Opening the calculator panel, hovering over examples to preview them, then clicking Arithmetic series and pressing Tab on the board.](media/panel.gif)

## What you can type

### Everyday math

| Type | Answer |
| --- | --- |
| `2 * (3 + 4) =` | 14 |
| `sqrt(144) =` | 12 |
| `10! =` | 3,628,800 |

Parentheses can go as deep as you like. You can use `×`, `÷`, `^` for powers, and words like `plus`, `times` and `divided by`.

### Percentages

![Typing percentages and unit conversions, each answer kept with Tab.](media/everyday.gif)

| Type | Answer |
| --- | --- |
| `15% of 86 =` | 12.9 |
| `20% off 1,499 =` | 1,199.2 |
| `1,200 + 7% =` | 1,284 |
| `10 as % of 40 =` | 25% |

### Units

| Type | Answer |
| --- | --- |
| `5 km in miles =` | 3.11 mi |
| `72 f in c =` | 22.22 °C |
| `60 mph in km/h =` | 96.56 km/h |

Length, weight, volume, area, temperature, time, speed, angles and data sizes all work.

### Money

![Converting dollars to baht, mixing dollars and baht, and converting bitcoin to euros.](media/money.gif)

Supported currencies: USD, EUR, GBP, JPY, CNY, KRW, INR, CHF and THB, plus Bitcoin (BTC), Ethereum (ETH), Solana (SOL), gold (XAU) and silver (XAG). You can also use symbols: `$`, `€`, `£`, `¥` and `฿`.

Exchange rates are updated every hour while you're online. When you're offline, the last rates it downloaded are used.

### Dates

![Adding days and weeks to today, and counting the weeks until Christmas.](media/dates.gif)

| Type | Answer |
| --- | --- |
| `today + 3 days =` | the date 3 days from now |
| `3 weeks from today =` | the date 3 weeks from now |
| `(25 Dec 2026 - today) in weeks =` | how many weeks are left |

Dates are written the way your browser writes them. With Thai settings, years are in the Buddhist Era, for example `today + 3 days = 4/12/2569`.

### Names for numbers

Give a number a name on one line, then use the name below it:

![Naming rent and food, adding them, then multiplying the previous answer by 12.](media/names.gif)

`prev` (or `ans`) is the answer on the line just above.

### Adding up a list

Type `sum` to add up every line above it, and `average` to average them. Each list ends at a blank line, so one note can hold several lists.

![A sticky note listing coffee, lunch and taxi costs, with sum = 395 THB at the bottom.](media/list.gif)

Words in front of a number, like `coffee`, are skipped.

### Series

| Type | Answer |
| --- | --- |
| `1 + 2 + 3 + ... + 7 =` | 28 |
| `1 + 2 + 4 + ... + 64 =` | 127 |
| `1 + 1/2 + 1/4 + ... =` | 2 |
| `geo(3, 2, 10) =` | 3,069 |
| `sum(k, 1, 100, k) =` | 5,050 |

When you write a series out with `...`, the terms before the dots set the pattern. Give two terms for steps of the same size (1, 2, 3), or three for a series that multiplies by the same number each time (1, 2, 4). Leave out the last term to add up a series that never ends, as long as its terms keep getting smaller.

`geo(first, ratio, count)` adds up a series that multiplies by the same number each time. `sum(k, from, to, ...)` adds up any formula in `k`.

## When no answer shows up

- Make sure the line ends with `=`, and that the cursor is on that line.
- Lines that mix things that don't go together, like `3 km + 2 kg`, have no answer.
- A series with no last term only has an answer when its terms keep getting smaller.
- Money needs exchange rates. If you have never been online with the calculator installed, currency conversions have no answer yet.

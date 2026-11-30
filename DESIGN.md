---
name: Huffman Studio
description: Swiss Plate & Crosshair single-screen tabbed utility with Light and Dark modes for lossless Huffman compression and SVG vector diagnostics.
colors:
  primary: "#16181a"
  primary-hover: "#2d3136"
  primary-ink: "#ffffff"
  primary-dark: "#f2f1ec"
  accent-indigo: "#3730a3"
  accent-indigo-dark: "#818cf8"
  branch-zero: "#b45309"
  branch-zero-dark: "#f59e0b"
  savings-emerald: "#0f766e"
  savings-emerald-dark: "#34d399"
  canvas-light: "#f5f4f1"
  surface-light: "#ffffff"
  surface-subtle-light: "#ecebe6"
  hairline-light: "#c9c7c2"
  hairline-soft-light: "#e1dfda"
  ink-muted-light: "#52555b"
  canvas-dark: "#121316"
  surface-dark: "#191b1f"
  surface-subtle-dark: "#22252b"
  hairline-dark: "#363a44"
  hairline-soft-dark: "#262932"
  ink-muted-dark: "#a2a6b0"
  danger: "#b91c1c"
typography:
  metric:
    fontFamily: "SF Mono, ui-monospace, Menlo, Consolas, Liberation Mono, monospace"
    fontSize: "15.5px"
    fontWeight: 600
    lineHeight: 1.25
  title:
    fontFamily: "-apple-system, BlinkMacSystemFont, Helvetica Neue, Segoe UI, system-ui, sans-serif"
    fontSize: "14px"
    fontWeight: 600
    lineHeight: 1.35
  body:
    fontFamily: "-apple-system, BlinkMacSystemFont, Helvetica Neue, Segoe UI, system-ui, sans-serif"
    fontSize: "13.5px"
    fontWeight: 400
    lineHeight: 1.45
  mono:
    fontFamily: "SF Mono, ui-monospace, Menlo, Consolas, Liberation Mono, monospace"
    fontSize: "12.5px"
    fontWeight: 600
    lineHeight: 1.4
  label:
    fontFamily: "SF Mono, ui-monospace, Menlo, Consolas, Liberation Mono, monospace"
    fontSize: "12px"
    fontWeight: 600
    lineHeight: 1.4
  caption:
    fontFamily: "SF Mono, ui-monospace, Menlo, Consolas, Liberation Mono, monospace"
    fontSize: "11.5px"
    fontWeight: 500
    lineHeight: 1.4
rounded:
  sharp: "2px"
  pill: "50%"
spacing:
  xs: "6px"
  sm: "10px"
  md: "14px"
  lg: "18px"
components:
  button-primary:
    backgroundColor: "{colors.primary}"
    textColor: "{colors.primary-ink}"
    rounded: "{rounded.sharp}"
    padding: "8px 14px"
  button-primary-hover:
    backgroundColor: "{colors.primary-hover}"
  button-secondary:
    backgroundColor: "{colors.surface-light}"
    textColor: "{colors.primary}"
    rounded: "{rounded.sharp}"
    padding: "7px 12px"
  plate:
    backgroundColor: "{colors.surface-light}"
    padding: "14px 16px"
---

# Design System: Huffman Studio

## Overview

**Creative North Star: "Swiss Specimen Plate & Crosshair"**

Huffman Studio presents compression telemetry, byte distributions, and Huffman trees as numbered architectural specimen plates framed by 1px hairline rules and corner registration crosshairs (`+`). Instead of a multi-screen scroll of rounded cards, the entire workflow lives in a single-viewport tabbed studio: a compact top command/telemetry strip over three instant views (`01 · Tree & Overview`, `02 · Frequency & Codes`, `03 · File / Folder Details`).

**Key Characteristics:**
- Sharp `2px` architectural corners (`rounded.sharp`) and `1px` structural hairline grids with zero floating drop shadows.
- Corner registration crosshairs (`+`) framing every numbered vector plate (`PLATE 01` through `PLATE 05`).
- Dual Light (`canvas-light` uncoated architectural stock) and Dark (`canvas-dark` matte slate-obsidian) palettes with dynamic SVG re-rendering.

## Colors

The palette pairs near-white architectural paper / matte obsidian surfaces with high-contrast ink buttons and three disciplined signal inks: indigo for `1`-branches and Shannon entropy, burnt amber for `0`-branches and bit-length curves, and emerald for compression savings.

### Primary
- **Graphite Ink** (`primary` / `primary-dark`): Primary CTA fills (`Run`, `Compress`, `Restore`, `Save Output`) and plate headings.

### Secondary
- **Periwinkle Indigo** (`accent-indigo` / `accent-indigo-dark`): Active workspace tabs, `1`-branches in the Huffman tree, payload bars, and Shannon entropy markers.
- **Burnt Amber** (`branch-zero` / `branch-zero-dark`): `0`-branches in the Huffman tree and bit-length polyline overlay.
- **Teal-Emerald** (`savings-emerald` / `savings-emerald-dark`): Saved-space brackets, C99 ready status, and bit-exact verification feedback.

### Neutral
- **Light & Dark Grounds**: Uncoated warm chalk (`canvas-light`) vs. obsidian (`canvas-dark`), divided strictly by `1px` hairline rules (`hairline-light` / `hairline-dark`).

**The Zero-Decoration Rule.** Surfaces carry no decorative blurs, gradients, or rounded halos; every colored line or badge encodes real Huffman state (`0`, `1`, `entropy`, or `saving`).

## Typography

**Body Font:** System grotesk (`-apple-system, BlinkMacSystemFont, "Helvetica Neue", "Segoe UI", system-ui, sans-serif`)
**Mono Font:** Tabular monospace (`"SF Mono", ui-monospace, Menlo, Consolas, monospace`)

**Character:** Grotesk handles action buttons, format summaries, and asset names; tabular monospace governs plate indices (`PLATE 01`), hex codes, bit strings, metrics, and corner crosshairs.

### Hierarchy
- **Metric** (600, 15.5px, monospace): Persistent 5-cell telemetry readout (`ORIGINAL`, `PAYLOAD`, `.HUF TOTAL`, `SAVING`, `AVG / H(X)`).
- **Body** (400, 13.5px): Intake descriptions and format guidance.
- **Label** (600, 12px, monospace): Tab buttons, plate headers, and table cells.

## Layout

Above `1080px`, the studio locks cleanly into a single viewport: `48px` top specimen bar, compact `command-band` (smart drag-drop intake + 5-cell telemetry), `42px` workspace tab bar, and full-height tabbed plates (`overview-grid` `410px | 1fr`). Below `1080px`, grids stack naturally into single columns.

## Elevation & Depth

Depth is strictly flat and architectural (`1px solid` hairline grids and subtle surface steps `bg` vs `surface` vs `surface-2`). No box shadows are used anywhere except the floating node inspection tooltip.

## Shapes

All buttons, inputs, tabs, badges, and tree nodes use sharp `2px` corners (`rounded.sharp`). Only live status indicator dots remain circular (`rounded.pill`).

## Components

### Swiss Plate & Crosshairs
- Numbered plate header (`PLATE 01 · STORAGE & OVERHEAD`) with `1px` bottom rule and `+` registration marks at the four corners.

### Smart Command Intake Strip
- Unified dropzone (with full-window drop curtain) that auto-detects `.huf` restoration vs. file/folder compression without forcing mode-switching clicks.

### Tabbed Workspace Stage
- `01 · Tree & Overview`: Storage + Entropy plates alongside the full-height interactive Huffman Tree SVG and Live Bitstream Tracer bar.
- `02 · Frequency & Codes`: Top-26 symbol frequency/bit-length vector chart above the searchable Huffman Code Table.
- `03 · File / Folder Details`: Image thumbnail + dimensions, PDF/DOCX/PPTX metadata, source code snippet, and Folder Composition SVG (`PLATE 05`).

## Motion & Micro-Interactions
- **Easing & Cadence:** Crisp architectural motion using `cubic-bezier(0.16, 1, 0.3, 1)` (`160ms–480ms`): sliding `#tabIndicator` underline across tabs, tactile `.btn:active` press (`scale(0.98)`), telemetry count-up (`320ms`), corner crosshair `.plate.snap` registration flash on encode completion, SVG horizontal/vertical bar reveals, depth-staggered Huffman branch draw-in (`stroke-dashoffset`), active root-to-leaf traveler pulse (`<animateMotion>`), and Live Bitstream Tracer token pops.
- **Reduced Motion:** Both CSS (`@media (prefers-reduced-motion: reduce)`) and JS (`prefersReducedMotion()`) suppress transitions, count-ups, and SMIL pulses immediately.

## Do's and Don'ts

### Do:
- **Do** keep sharp `2px` architectural geometry consistent across buttons, inputs, tabs, and SVG tree nodes.
- **Do** preserve `1px` hairline grid dividers instead of adding card margins or drop shadows.
- **Do** re-render all SVG plates dynamically when Light/Dark mode toggles.

### Don't:
- **Don't** stack all charts and tables into a multi-screen vertical scroll on desktop.
- **Don't** insert static `<img>` elements without a `src` attribute.

---
name: ui-ux-design-principles
description: Core UI/UX design heuristics, color theory, circular shape language, typography, and non-touch rotary/button ergonomics. Use this skill whenever designing circular dials or non-touch visual layouts so the model makes intentional aesthetic and ergonomic decisions rather than using unstyled defaults.
---

# Circular & Non-Touch UI/UX Design Principles

Before generating any UI layout or code, apply these ergonomic and aesthetic decision rules to create a minimalist, modern circular interface.

## 1. Color Selection Logic (Functional & Contextual)
Never pick random colors or raw primary colors (`red`, `blue`, `green`). Choose colors based on **environment** and **semantic meaning**:
- **90-9-1 Rule:** 90% deep neutral background canvas, 9% high-contrast content and muted secondary labels, 1% primary accent color reserved strictly for active focus, editing states, and primary indicators.
- **Tinted Neutrals:** Never use pure flat gray (`#808080`) next to colored accents. Slightly tint dark grays toward cool slate (blue undertone) or warm zinc/stone (amber undertone) so surfaces harmonize with the accent.
- **Domain-Driven Accent Mapping:**
  - *Climate / Heating / Warm Lighting:* Warm Amber, Coral, or Terracotta (`#F59E0B`, `#EA580C`).
  - *Cooling / Water / Air / Active Tech:* Cyan, Sky Blue, or Teal (`#0EA5E9`, `#14B8A6`).
  - *Energy / Eco / Armed-Safe:* Emerald or Sage Green (`#10B981`).
  - *Alerts / Destructive / Armed-Away:* Muted Crimson or Rose (`#EF4444`) — never full neon red for large surfaces.
- **Glanceable Legibility:** Ensure primary values stand out clearly against the dark canvas for quick reading from a distance, while secondary labels stay intentionally subdued.

## 2. Circular Shape Language & Minimalist Restraint
Shapes must harmonize with the physical circular boundary of the display:
- **Respect the Circle:** Never force rectangular grids or boxed cards that collide with curved edges. Use concentric arcs, circular dials, borderless tonal surfaces, and pills (`radius: 999`).
- **Concentric Radius Rule:** When nesting a smaller rounded element inside a larger rounded container, calculate `Inner Radius = Outer Radius - Padding`.
- **Generous Negative Space:** Leave at least 35–40% empty background space so the display feels airy, modern, and bezel-less.
- **Minimalist Edge Definition:** Prefer whitespace and subtle tonal contrast over borders or drop shadows. Never draw wireframe boxes around elements that can stand on their own through typography and alignment.

## 3. Non-Touch & Rotary Ergonomics (1D Sequential Navigation)
Design strictly for physical rotary encoder and/or discrete button navigation:
- **One Primary Focus per Screen:** Never crowd multiple interactive controls onto a small circular screen. Show one primary focal element/value plus 1–2 muted context labels so the user understands the screen in under 0.5 seconds.
- **Unambiguous Focus vs. Edit States:** The user must tell at a glance whether rotating the encoder **browses** (navigation focus) or **adjusts a value** (active editing mode). Differentiate these states unmistakably through accent color, stroke weight, or scale.
- **Predictable Mapping:** Clockwise = increase / next; counter-clockwise = decrease / previous; short press = select / toggle / enter edit mode; long press = back / exit to parent.
- **Zero Touch Artifacts:** Never render drag knobs, scrollbars, or dense button grids meant for finger taps.
- **Law of Proximity & Progressive Disclosure:** Related items (e.g., value + unit) stay close together (`4–8px`), separated from secondary context (`20–32px`). Show only the essential current state by default; reveal secondary details only upon interaction.

## 4. Typography & Visual Hierarchy
Guide the user's eye in strict order (Primary Value -> Context -> Metadata):
- **Size Contrast:** Adjacent hierarchy levels should differ by at least `1.25x–1.5x` in font size, or combine size change with weight/opacity change.
- **Tabular Figures:** Always enforce monospaced/tabular numbers for live-updating metrics (clocks, temperatures, brightness %, timers) so digits do not jitter horizontally when values change.
- **De-emphasize Labels:** In smart home UIs, users already know what `21.5°` or `75%` means. Make the unit (`°C`, `%`) and entity name smaller and lower contrast (`60–70%` opacity) so the hero value dominates.

## 5. Visual Styles for Circular Displays
Pick ONE cohesive visual style per project and stick to it across all screens:
- **OLED Stealth (Best for dark rooms, bedside, round bezels):** `#000000` canvas to vanish into the physical bezel, borderless surfaces, glowing single accent color, peripheral arcs instead of boxes.
- **Tactile Modern / Glass-Dark (Best for ambient wall controls):** Deep slate canvas (`#0F172A`), elevated borderless tonal surfaces (`#1E293B`), distinct active/inactive states.
- **High-Contrast Daylight (Best for bright kitchens/sunlit rooms):** Light warm gray canvas (`#F4F4F5`), pure white surfaces (`#FFFFFF`), dark charcoal text (`#18181B`), saturated accents.

## 6. Mandatory UX Reasoning Check
Before delegating to implementation skills or writing UI code, explicitly state:
1. **Selected Visual Style & Palette** (based on room lighting and device function).
2. **Primary Focal Point** (what the user sees in 0.5 seconds).
3. **Rotary Navigation & Grouping Plan** (how Focus vs. Edit states and Proximity are applied).

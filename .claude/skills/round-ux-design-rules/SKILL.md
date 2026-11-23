---
name: ui-ux-design-principles
description: Core UI/UX design heuristics, color theory, shape language, typography, and visual styling rules. Use this skill whenever designing user interfaces, dashboards, or visual layouts so the model makes intentional aesthetic and ergonomic decisions rather than using unstyled defaults.
---

# Universal UI/UX Design Principles & Decision Framework

Before generating any UI layout or code, apply these ergonomic and aesthetic decision rules to choose the right visual system for the specific use case.

## 1. Color Selection Logic (Functional & Contextual)
Never pick random colors or raw HTML/primary colors (`red`, `blue`, `green`). Choose colors based on **environment** and **semantic meaning**:
- **60-30-10 Rule:** 60% neutral background canvas, 30% secondary surface/container tone, 10% primary accent color reserved strictly for active states and primary calls-to-action.
- **Tinted Neutrals:** Never use pure flat gray (`#808080`) next to colored accents. Slightly tint dark grays toward cool slate (blue undertone) or warm zinc/stone (amber undertone) so surfaces harmonize with the accent.
- **Domain-Driven Accent Mapping:**
    - *Climate / Heating / Warm Lighting:* Warm Amber, Coral, or Terracotta (`#F59E0B`, `#EA580C`).
    - *Cooling / Water / Air / Active Tech:* Cyan, Sky Blue, or Teal (`#0EA5E9`, `#14B8A6`).
    - *Energy / Eco / Armed-Safe:* Emerald or Sage Green (`#10B981`).
    - *Alerts / Destructive / Armed-Away:* Muted Crimson or Rose (`#EF4444`) — never full neon red for large surfaces.
- **Contrast Minimums:** Maintain at least `4.5:1` contrast ratio for readable text and `3:1` for active icons/controls against their immediate container background.

## 2. Shape Language & Border Radius Harmony
Shapes communicate function and physical affordance:
- **Concentric Radius Rule:** When nesting a smaller rounded element inside a larger rounded container, calculate `Inner Radius = Outer Radius - Padding`. Mismatched radii look amateurish.
- **Shape Semantics:**
    - *Pills / Full Circles:* Best for binary toggles, status badges, rotary dials, and circular screens (reinforces touch affordance).
    - *Soft Rounded Rectangles (12–16px):* Best for grouping related sensor data or media cards.
    - *Sharp / Micro-rounded (4–6px):* Best for dense data tables, technical logs, or industrial telemetry.
- **Edge Definition:** On dark backgrounds, define container boundaries using a subtle `1px` border slightly lighter than the surface (e.g., surface `#18181B` + border `#27272A`) rather than drop shadows (which disappear on dark canvases).

## 3. Spatial Grouping & Ergonomics (Gestalt & Fitts's Law)
- **Law of Proximity:** Related items (e.g., temperature value + unit + target setpoint) must be closer to each other (`4–8px`) than to unrelated controls (`20–32px`).
- **Fitts's Law (Touch Ergonomics):** The most frequently used action must be the largest target and placed in the easiest-to-reach zone (center or bottom-center thumb arc). Destructive or rare actions (reset, settings) must be smaller and separated to prevent accidental taps.
- **Progressive Disclosure:** Never expose all controls at once. Show *current state* by default; reveal *fine-tuning controls* only on tap/interaction or secondary views.

## 4. Typography & Visual Hierarchy
Guide the user's eye in strict order (Primary Value -> Context -> Metadata):
- **Size Contrast:** Adjacent hierarchy levels should differ by at least `1.25x–1.5x` in font size, or combine size change with weight/opacity change.
- **Tabular Figures:** Always enforce monospaced/tabular numbers for live-updating metrics (clocks, temperatures, power watts, timers) so digits do not jitter horizontally when values change.
- **De-emphasize Labels:** In smart home UIs, users already know what `21.5°` means. Make the unit (`°C`) and label (`Living Room`) smaller and lower contrast (`60–70%` opacity) so the value dominates.

## 5. Style Selection by Hardware & Use Case
Pick ONE cohesive visual style per project and stick to it across all screens:
- **OLED Stealth (Best for dark rooms, bedside, round bezels):** `#000000` canvas, ultra-thin `1px` borders, glowing single accent color, zero filled boxes unless active.
- **Tactile Modern / Glass-Dark (Best for wall panels & tablets):** Deep slate canvas (`#0F172A`), elevated cards (`#1E293B`), clear button elevation, distinct active/inactive states.
- **High-Contrast Daylight (Best for bright kitchens/sunlit rooms):** Light warm gray canvas (`#F4F4F5`), pure white cards (`#FFFFFF`), dark charcoal text (`#18181B`), saturated accents.

## 6. Mandatory UX Reasoning Check
Before delegating to implementation skills, explicitly state:
1. **Selected Visual Style & Palette** (based on room lighting & device function).
2. **Primary Focal Point** (what the user sees in 0.5 seconds).
3. **Touch & Grouping Plan** (how Fitts's Law and Proximity are applied).

<!-- source: https://m3.material.io/components/navigation-rail/specs -->

Navigation rail
Navigation rails let people switch between UI views on mid-sized devices
Resources
Overview
Specs
Guidelines
Accessibility
On this page
Variants
Configurations
Tokens & specs
Anatomy
Color
States
Measurements
Common layouts
Baseline navigation rail
Variants

Collapsed navigation rail

Expanded navigation rail

Baseline variants

The baseline navigation rail is no longer recommended, and should be replaced by the collapsed navigation rail. View baseline tokens

The baseline navigation rail is no longer recommended

Variant

M3

M3 Expressive

Collapsed navigation rail

--

Available

Expanded navigation rail

--

Available

Navigation rail (baseline)

Available

Not recommended.

Use collapsed navigation rail.

Configurations
Expanded layout: standard
Expanded layout: modal

Category

Configuration

M3

M3 Expressive

Expanded layout

Standard (default)

Available as navigation drawer

Available

Modal

Available as navigation drawer

Available

Expanded behavior

Hide when collapsed

--

Available

Tokens & specs

Browse the component elements, attributes, tokens, and their values. Learn about design tokens

search
visibility
grid_view
Token
Value
Anatomy

Collapsed and expanded navigation rail elements:

Container
Menu (optional)
FAB or Extended FAB (optional)
Icon
Active indicator
Label text
Large badge (optional)
Large badge label (optional)
Small badge (optional)
Color

Color values are implemented through design tokens. For designers, this means working with color values that correspond with tokens; in implementation, a color value will be a token that references a value. Learn more about design tokens

Navigation rail color roles used for light and dark schemes:

Surface container (optional)

On secondary container

Secondary container

Secondary (vertical), On secondary container (horizontal)

On surface variant

On surface variant

Error

On error

Error

States

States are visual representations used to communicate the status of a component or an interactive element.

The navigation item’s target area always spans the full width of the nav rail, even if the item container hugs its contents.

Enabled
Hovered
Focused
Pressed
Measurements

Navigation rail padding and size measurements

Common layouts
Three navigation items
Three navigation items with a menu
Three navigation items with a FAB
Three navigation items with a menu and FAB

Baseline navigation rail
Container
Menu icon (optional)
Icon
Active indicator
Label text
Large badge label (optional)
Large badge (optional)
Badge (optional)
Tokens & specs
Navigation rail (baseline)
arrow_drop_down
search
visibility
grid_view
expand_all
Token
Value
folder
Enabled
keyboard_arrow_down
folder
Hovered
keyboard_arrow_down
folder
Focused
keyboard_arrow_down
folder
Pressed (ripple)
keyboard_arrow_down
Color

Color values are implemented through design tokens. For design, this means working with color values that correspond with tokens. For implementation, a color value will be a token that references a value. Learn more about design tokens

Navigation rail color roles used for light and dark themes:

On secondary container
Secondary container
On surface
On surface variant
On surface variant
Error
On error
Error
States

States are visual representations used to communicate the status of a component or interactive element.

Navigation rail states:

Enabled (on active destination)
Hovered (on active destination)
Focused (on active destination)
Pressed (on active destination)
Enabled (on inactive destination)
Hovered (on inactive destination)
Focused (on inactive destination)
Pressed (on inactive destination)
Measurements

Navigation rail size measurements

Navigation rail padding and margin measurements

Configurations

Common arrangements of elements within a navigation rail.

With a menu
With a FAB
With menu and FAB, without labels
All destinations with text labels
With menu, FAB, and label text for all destinations

<!-- source: https://m3.material.io/components/navigation-bar/specs -->

Navigation bar
Navigation bars let people switch between UI views on smaller devices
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
Baseline navigation bar
Measurements
Configurations
Variants
Flexible navigation bar
Baseline variants

The baseline nav bar is no longer recommended, and should be replaced by the flexible nav bar, which is shorter and supports horizontal navigation items in medium windows. View baseline nav bar specs

Navigation bar (not recommended)

Variant

M3

M3 Expressive

Flexible navigation bar

--

Available

Navigation bar

Available

Not recommended.

Use flexible navigation bar.

Configurations

In compact windows, navigation bars use vertical items. In medium windows, navigation bars should use horizontal items.

Vertical navigation items

Horizontal navigation items

Category

Configuration

M3

M3 Expressive

Navigation item layout

Vertical (default)

Available

Available

Horizontal

--

Available

Tokens & specs

Use the table's menu to switch between token sets for the navigation bar and the nav items. Learn about design tokens

search
visibility
grid_view
Token
Value
Anatomy
Container

Icon

Label text

Active indicator

Small badge (optional)

Large badge (optional)

Large badge label
Color

Color values are implemented through design tokens. For designers, this means working with color values that correspond with tokens; in implementation, a color value will be a token that references a value. Learn more about design tokens

Navigation bar color roles used for light and dark schemes:

Surface container

On-secondary container

Secondary

Secondary container

On-surface variant

On-surface variant

For badge color roles, go to badge specs.

States

States are visual representations used to communicate the status of a component or an interactive element.

Enabled

Hovered (8% state layer)

Focused (10% state layer)

Pressed (10% state layer)
Measurements

The navigation bar stretches the full window width.

Navigation bar padding and size measurements

Vertical navigation items dynamically change width to equally fit the container. Horizontal navigation items have a fixed width, so extra space is added to the ends of the navigation bar instead.

Navigation bar width and margins for compact and medium windows.

Vertical navigation item

Margin from window edge
Horizontal navigation item

Baseline navigation bar
Container

Icon

Label text

Active indicator

Small badge

Large badge

Large badge label
Tokens & specs

These tokens are for the baseline navigation bar.

search
visibility
grid_view
Token
Value
Color

Color values are implemented through design tokens. For designers, this means working with color values that correspond with tokens; in implementation, a color value will be a token that references a value. Learn more about design tokens

Navigation bar color roles used for light and dark schemes:

Surface

On secondary container

On surface

Secondary container

On surface variant

On surface variant

For badge color roles, go to badge specs.

States

States are visual representations used to communicate the status of a component or an interactive element.

Navigation bar states:

Enabled

Hovered

Focused

Pressed
Measurements

Navigation bar padding and size measurements

Navigation bar target size and margins

Configurations
3 destinations

4 destinations

5 destinations

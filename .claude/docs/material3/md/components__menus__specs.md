<!-- source: https://m3.material.io/components/menus/specs -->

Menus
Menus display a list of choices on a temporary surface
Resources
flutter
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
Menu (baseline)
Variants
Vertical menus

Use vertical menus for a more expressive look and feel, including rounded corners, standard and vibrant color styles, more selection states, and submenu motion.

Vertical menu with gap
Vertical menu with divider
Baseline variant

In M3 Expressive, baseline menu is still available to use, but doesn’t have the latest shapes, color styles, selection states, and motion. See baseline menu specs

A baseline menu has square corners, as compared to a vertical menu’s round corners and expressive styling

Variant

M3

M3 Expressive

Vertical menus

--

Available

Menu ( baseline)

Available

Available

Configurations
Vertical menus layout
Standard
Grouped
Category
Configuration
M3
M3 Expressive

Color	Standard	Available	Available
Vibrant	--	Available
Layout	Standard	Available	Available
Grouped	--	Available
Tokens & specs

Browse the component elements, attributes, tokens, and their values. Learn about design tokens

Anatomy
Vertical menus
Menu item
Leading icon (optional)
Menu item text
Trailing icon (optional)
Badge (optional)
Trailing text (optional)
Container
Supporting text (optional)
Label text (optional)
Gap (optional)
Divider (optional)

Color

Color values are implemented through design tokens. For designers, this means working with color values that correspond with tokens. In implementation, a color value will be a token that references a value. Learn more about design tokens

Menus have two color mappings:

Standard: Surface-based
Vibrant: Tertiary-based

These mappings provide options for lower or higher visual emphasis. Vibrant menus are more prominent so should be used sparingly.

Standard color scheme
Vibrant color scheme
Standard colors

Vertical menus color roles used for light and dark themes:

On surface variant
On surface
On surface (state layer)
Surface container low
On surface variant
On surface variant
Tertiary container (selected)
On tertiary container (selected)
On surface variant
On surface variant
On tertiary container (selected)

Vibrant colors

Vertical menus color roles used for light and dark themes:

On tertiary container
On tertiary container
On tertiary container (state layer)
Tertiary container
On tertiary container
On tertiary container
Tertiary (selected)
On tertiary (selected)
On tertiary container
On tertiary container
On tertiary (selected)
States

States are visual representations used to communicate the status of a component or an interactive element. More on interaction states

Shape morphing in vertical menus creates an expressive active state. As focus moves between submenus, the corner shape changes to highlight the active menu. More on menu focus

Enabled
Disabled
Hovered
Focused
Pressed
Active (main menu reveals submenu)

Measurements

Vertical menu padding and size measurements

Menu (baseline)

The baseline menu variant is available and continues to work in existing products. However, M3 expressive vertical menus are recommended for new designs.

Baseline tokens & specs

Browse the component elements, attributes, tokens, and their values. Learn about design tokens

Anatomy
List item
List item leading icon
List item trailing icon
Container
List item trailing text
Divider

Color

Baseline menu color roles used for light and dark themes:

On surface variant
On surface
On surface - opacity: 0.08
Surface container
On surface variant
On surface variant
On surface variant
Surface container highest
Outline variant
States
Default menu items
Enabled
Disabled
Hovered
Focused
Pressed
Selected menu items
Enabled
Disabled
Hovered
Focused
Pressed

State specs are in the token module above

Measurements

Baseline menu padding and size measurements

Attribute
Value

Container width
112dp min, 280dp max
Corner radius
4dp
Vertical label text alignment
Center-aligned
Horizontal label text alignment
Start-aligned
Left/right padding
12dp
Left/right padding with-icon
12dp
List item height
48dp
Padding between elements within a list item
12dp
Divider top/bottom padding
8dp
Divider height
1dp
Divider width
Dynamic
Leading/trailing icon size
24dp
Configurations

A baseline menu appears when a person interacts with a button, action, or other control.

A few examples:

Button
Text field
Icon button
Selected text

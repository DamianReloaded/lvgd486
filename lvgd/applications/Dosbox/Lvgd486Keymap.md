# LVGD486 Joystick Key Mapping

DOSBox can map VGD joystick directions and buttons to keyboard keys using an optional `keymap.vgd` configuration file.

## File location

Place `keymap.vgd` in the same directory as the game executable.

For example:

```
/games/keen/
    KEEN1.EXE
    keymap.vgd
```

The mapper automatically looks for this file when a game is launched.

If the file is missing or contains no valid mappings, the built-in default mapping is used.

## Configuration syntax

Each line maps one joystick input to one or more keyboard keys:

```
input=key
```

Multiple keys can be assigned to the same input by separating them with commas:

```
button0=leftctrl,enter
```

Input names and key names are case-insensitive. Spaces around names are ignored.

## Available joystick inputs

| Input                   | Description      |
| ----------------------- | ---------------- |
| `up`                    | Joystick up      |
| `down`                  | Joystick down    |
| `left`                  | Joystick left    |
| `right`                 | Joystick right   |
| `button0` to `button31` | Joystick buttons |

Button numbering starts at `button0`.

## Available keyboard keys

The following key names are supported:

- **Letters:** `a` to `z`
- **Numbers:** `0` to `9`
- **Function keys:** `f1` to `f12`
- **Modifiers:** `leftctrl`, `rightctrl`, `leftalt`, `rightalt`, `leftshift`, `rightshift`
- **Common keys:** `esc`, `tab`, `backspace`, `enter`, `space`
- **Arrow keys:** `up`, `down`, `left`, `right`
- **Navigation:** `insert`, `home`, `pageup`, `delete`, `end`, `pagedown`
- **Lock keys:** `capslock`, `scrolllock`, `numlock`
- **Keypad:** `kp0` to `kp9`, `kpdivide`, `kpmultiply`, `kpminus`, `kpplus`, `kpenter`, `kpperiod`
- **Other keys:** `grave`, `minus`, `equals`, `backslash`, `leftbracket`, `rightbracket`, `semicolon`, `quote`, `period`, `comma`, `slash`, `printscreen`, `pause`

## Example configuration

This configuration provides a typical Commander Keen-style layout:

```
# Joystick directions
up=up
down=down
left=left
right=right

# Joystick buttons
button0=leftctrl
button1=space
button2=leftshift
button3=enter
button4=esc
```

You can also assign multiple keys to a single button:

```
button0=leftctrl,enter
```

Lines beginning with `#` or `;` are treated as comments.

## Default mapping

When no valid configuration is found, the following mapping is used:

| Joystick input | Keyboard key |
| -------------- | ------------ |
| Up             | Up           |
| Down           | Down         |
| Left           | Left         |
| Right          | Right        |
| Button 0       | Left Ctrl    |
| Button 1       | Space        |
| Button 2       | Left Shift   |
| Button 3       | Enter        |
| Button 4       | Esc          |
| Button 5       | A            |
| Button 6       | S            |
| Button 7       | D            |
| Button 8       | Z            |
| Button 9       | X            |
| Button 10      | C            |

**Note:** A configuration file replaces the default mapping. Only inputs explicitly configured in the file will have mappings.

Clarify partial configuration behaviorExplain duplicate input definitions
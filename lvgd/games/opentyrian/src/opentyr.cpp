/*
 * OpenTyrian: A modern cross-platform port of Tyrian
 * Copyright (C) The OpenTyrian Development Team
 *
 * This program is free software; you can redistribute it and/or
 * modify it under the terms of the GNU General Public License
 * as published by the Free Software Foundation; either version 2
 * of the License, or (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program; if not, write to the Free Software
 * Foundation, Inc., 51 Franklin Street, Fifth Floor, Boston, MA  02110-1301, USA.
 */
#include "opentyr.h"

#include "config.h"
#include "demo.h"
#include "destruct.h"
#include "editship.h"
#include "episodes.h"
#include "file.h"
#include "font.h"
#include "fonthand.h"
#include "helptext.h"
#include "joystick.h"
#include "jukebox.h"
#include "keyboard.h"
#include "logging.h"
#include "loudness.h"
#include "mainint.h"
#include "mouse.h"
#include "mtrand.h"
#include "network.h"
#include "nortsong.h"
#include "nortvars.h"
#include "opentyrian_version.h"
#include "palette.h"
#include "params.h"
#include "picload.h"
#include "sprite.h"
#include "tyrian2.h"
#include "varz.h"
#include "vga256d.h"
#include "video.hpp"
#include "video_scale.h"
#include "xmas.h"

#include "vgd/Display/DisplayMode13h.hpp"
#include "vgd/Input/Keyboard.hpp"
#include "vgd/Input/Mouse.hpp"
#include "vgd/Input/Joystick.hpp"
#include "vgd/Sound/Sound.hpp"
#include "vgd/Sound/AudioMixer.hpp"
#include "vgd/Sound/Midi.hpp"
#include "vgd/Sound/MidiPcm.hpp"
#include "vgd/Sound/MidiPlayer.hpp"
#include "vgd/Util/UniquePtr.hpp"

#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

const char *opentyrian_str = "OpenTyrian";
const char *opentyrian_version = OPENTYRIAN_VERSION;

static size_t getDisplayPickerItemsCount(void)
{
    return 1;
}

static const char *getDisplayPickerItem(size_t i, char *buffer, size_t bufferSize)
{
    (void)i;
    (void)buffer;
    (void)bufferSize;
    return "Mode 13h";
}

static size_t getScalerPickerItemsCount(void)
{
	return (size_t)scalers_count;
}

static const char *getScalerPickerItem(size_t i, char *buffer, size_t bufferSize)
{
	(void)buffer, (void)bufferSize;

	return scalers[i].name;
}

static size_t getScalingModePickerItemsCount(void)
{
	return (size_t)ScalingMode_MAX;
}

static const char *getScalingModePickerItem(size_t i, char *buffer, size_t bufferSize)
{
	(void)buffer, (void)bufferSize;

	return scaling_mode_names[i];
}

void setupMenu(void)
{
	typedef enum
	{
		MENU_ITEM_END = -1,
		MENU_ITEM_NONE = 0,
		MENU_ITEM_DONE,
		MENU_ITEM_GRAPHICS,
		MENU_ITEM_SOUND,
		MENU_ITEM_JUKEBOX,
		MENU_ITEM_DESTRUCT,
		MENU_ITEM_DISPLAY,
		MENU_ITEM_SCALER,
		MENU_ITEM_SCALING_MODE,
		MENU_ITEM_MUSIC_VOLUME,
		MENU_ITEM_SOUND_VOLUME,
	} MenuItemId;

	typedef enum
	{
		MENU_NONE = 0,
		MENU_SETUP,
		MENU_GRAPHICS,
		MENU_SOUND,
	} MenuId;

	typedef struct
	{
		MenuItemId id;
		const char *name;
		const char *description;
		size_t (*getPickerItemsCount)(void);
		const char *(*getPickerItem)(size_t i, char *buffer, size_t bufferSize);
	} MenuItem;

	typedef struct
	{
		const char *header;
		const MenuItem items[6];
	} Menu;

	static const Menu menus[] =
	{
		{ NULL, { { MENU_ITEM_END, NULL, NULL, NULL, NULL } } },
		{
			"Setup",
			{
				{ MENU_ITEM_GRAPHICS, "Graphics...", "Change the graphics settings.", NULL, NULL },
				{ MENU_ITEM_SOUND, "Sound...", "Change the sound settings.", NULL, NULL },
				{ MENU_ITEM_JUKEBOX, "Jukebox", "Listen to the music of Tyrian.", NULL, NULL },
				{ MENU_ITEM_DONE, "Done", "Return to the main menu.", NULL, NULL },
				{ MENU_ITEM_END, NULL, NULL, NULL, NULL }
			}
		},
		{
			"Graphics",
			{
				{ MENU_ITEM_DISPLAY, "Display:", "Change the display mode.", getDisplayPickerItemsCount, getDisplayPickerItem },
				{ MENU_ITEM_SCALER, "Scaler:", "Change the pixel art scaling algorithm.", getScalerPickerItemsCount, getScalerPickerItem },
				{ MENU_ITEM_SCALING_MODE, "Scaling Mode:", "Change the scaling mode.", getScalingModePickerItemsCount, getScalingModePickerItem },
				{ MENU_ITEM_DONE, "Done", "Return to the previous menu.", NULL, NULL },
				{ MENU_ITEM_END, NULL, NULL, NULL, NULL }
			}
		},
		{
			"Sound",
			{
				{ MENU_ITEM_MUSIC_VOLUME, "Music Volume", "Change volume with the left/right arrow keys.", NULL, NULL },
				{ MENU_ITEM_SOUND_VOLUME, "Sound Volume", "Change volume with the left/right arrow keys.", NULL, NULL },
				{ MENU_ITEM_DONE, "Done", "Return to the previous menu.", NULL, NULL },
				{ MENU_ITEM_END, NULL, NULL, NULL, NULL }
			}
		}
	};

	char buffer[100];

	if (shopSpriteSheet.data == NULL)
		JE_loadCompShapes(&shopSpriteSheet, '1');  // need mouse pointer sprites

	bool restart = true;

	MenuId menuParents[COUNTOF(menus)] = { MENU_NONE };
	size_t selectedMenuItemIndexes[COUNTOF(menus)] = { 0 };
	MenuId currentMenu = MENU_SETUP;
	MenuItemId currentPicker = MENU_ITEM_NONE;
	size_t pickerSelectedIndex = 0;

	const int xCenter = 320 / 2;
	const int yMenuHeader = 4;
	const int xMenuItem = 45;
	const int xMenuItemName = xMenuItem;
	const int wMenuItemName = 135;
	const int xMenuItemValue = xMenuItemName + wMenuItemName;
	const int wMenuItemValue = 95;
	const int wMenuItem = wMenuItemName + wMenuItemValue;
	const int yMenuItems = 37;
	const int dyMenuItems = 21;
	const int hMenuItem = 13;

	for (; ; )
	{
		setFrameCount(1);

		if (restart)
		{
			JE_loadPic(VGAScreen2, 2, false);
			fill_rectangle_wh(VGAScreen2, 0, 192, 320, 8, 0);
		}

		// Restore background.
		memcpy(VGAScreen->pixels, VGAScreen2->pixels, (size_t)VGAScreen->pitch * VGAScreen->h);

		const Menu *menu = &menus[currentMenu];

		// Draw header.
		drawFontHvShadowAligned(VGAScreen, xCenter, yMenuHeader, menu->header, FONT_LARGE, ALIGN_CENTER, 15, -3, false, 2);

		int yPicker = 0;
		const int dyPickerItem = 15;
		const int dyPickerItemPadding = 2;
		const int hPickerItem = dyPickerItem - dyPickerItemPadding;

		size_t *const selectedMenuItemIndex = &selectedMenuItemIndexes[currentMenu];
		const MenuItem *const menuItems = menu->items;

		// Draw menu items.

		size_t menuItemsCount = 0;
		for (size_t i = 0; menuItems[i].id != MENU_ITEM_END; ++i)
		{
			menuItemsCount += 1;

			const MenuItem *const menuItem = &menuItems[i];

			const int y = yMenuItems + dyMenuItems * i;

			const bool selected = i == *selectedMenuItemIndex;
			const bool disabled = currentPicker != MENU_ITEM_NONE && !selected;

			if (selected)
				yPicker = y;

			const char *const name = menuItem->name;

			drawFontHvShadow(VGAScreen, xMenuItemName, y, name, FONT_NORMAL, 15, -3 + (selected ? 2 : 0) + (disabled ? -4 : 0), false, 2);

			switch (menuItem->id)
			{
			case MENU_ITEM_DISPLAY:
				drawFontHvShadow(VGAScreen, xMenuItemValue, y, "Mode 13h", FONT_NORMAL, 15,
					-3 + (selected ? 2 : 0) + (disabled ? -4 : 0), false, 2);
				break;

			case MENU_ITEM_SCALER:
				drawFontHvShadow(VGAScreen, xMenuItemValue, y, scalers[scaler].name, FONT_NORMAL, 15, -3 + (selected ? 2 : 0) + (disabled ? -4 : 0), false, 2);
				break;

			case MENU_ITEM_SCALING_MODE:
				drawFontHvShadow(VGAScreen, xMenuItemValue, y, scaling_mode_names[scaling_mode], FONT_NORMAL, 15, -3 + (selected ? 2 : 0) + (disabled ? -4 : 0), false, 2);
				break;

			case MENU_ITEM_MUSIC_VOLUME:
				JE_barDrawShadow(VGAScreen, xMenuItemValue, y, 1, music_disabled ? 170 : 174, (tyrMusicVolume + 4) / 8, 2, 10);
				JE_rectangle(VGAScreen, xMenuItemValue - 2, y - 2, xMenuItemValue + 96, y + 11, 242);
				break;

			case MENU_ITEM_SOUND_VOLUME:
				JE_barDrawShadow(VGAScreen, xMenuItemValue, y, 1, samples_disabled ? 170 : 174, (fxVolume + 4) / 8, 2, 10);
				JE_rectangle(VGAScreen, xMenuItemValue - 2, y - 2, xMenuItemValue + 96, y + 11, 242);
				break;

			default:
				break;
			}
		}

		// Draw status text.
		JE_textShade(VGAScreen, xMenuItemName, 190, menuItems[*selectedMenuItemIndex].description, 15, 4, PART_SHADE);

		// Draw picker box and items.

		if (currentPicker != MENU_ITEM_NONE)
		{
			const MenuItem *selectedMenuItem = &menuItems[*selectedMenuItemIndex];
			const size_t pickerItemsCount = selectedMenuItem->getPickerItemsCount();

			const int hPicker = dyPickerItem * pickerItemsCount - dyPickerItemPadding;
			yPicker = MIN(yPicker, 200 - 10 - (hPicker + 5 + 2));

			JE_rectangle(VGAScreen, xMenuItemValue - 5, yPicker- 3, xMenuItemValue + wMenuItemValue + 5 - 1, yPicker + hPicker + 3 - 1, 248);
			JE_rectangle(VGAScreen, xMenuItemValue - 4, yPicker- 4, xMenuItemValue + wMenuItemValue + 4 - 1, yPicker + hPicker + 4 - 1, 250);
			JE_rectangle(VGAScreen, xMenuItemValue - 3, yPicker- 5, xMenuItemValue + wMenuItemValue + 3 - 1, yPicker + hPicker + 5 - 1, 248);
			fill_rectangle_wh(VGAScreen, xMenuItemValue - 2, yPicker - 2, wMenuItemValue + 2 + 2, hPicker + 2 + 2, 224);

			for (size_t i = 0; i < pickerItemsCount; ++i)
			{
				const int y = yPicker + dyPickerItem * (int)i;

				const bool selected = i == pickerSelectedIndex;

				const char *value = selectedMenuItem->getPickerItem(i, buffer, sizeof buffer);

				drawFontHvShadow(VGAScreen, xMenuItemValue, y, value, FONT_NORMAL, 15, -3 + (selected ? 2 : 0), false, 2);
			}
		}

		if (restart)
		{
			mouseCursor = MOUSE_POINTER_NORMAL;

			fade_palette(colors, 10, 0, 255);

			restart = false;
		}

		JE_mouseStart();
		JE_showVGA();
		JE_mouseReplace();

		int oldFullscreenDisplay = fullscreen_display;
		while (true)
		{
			waitUntilElapsed();

			// If full-screen is toggled via keyboard shortcut then display
			// setting needs to be updated.
			if (fullscreen_display != oldFullscreenDisplay)
				break;

			if (hasInput(INPUT_ANY))
				break;

			setFrameCount(1);
		}

		if (currentPicker == MENU_ITEM_NONE)
		{
			// Handle menu item interaction.

			bool action = false;

			MouseInput mouseInput;
			KeyboardInput keyboardInput;

			if (mouseGetInput(INPUT_ANY, &mouseInput))
			{
				// Find menu item name or value that was hovered or clicked.
				if (mouseInput.x >= xMenuItem && mouseInput.x < xMenuItem + wMenuItem)
				{
					for (size_t i = 0; i < menuItemsCount; ++i)
					{
						const int yMenuItem = yMenuItems + dyMenuItems * i;
						if (mouseInput.y >= yMenuItem && mouseInput.y < yMenuItem + hMenuItem)
						{
							if (*selectedMenuItemIndex != i)
							{
								JE_playSampleNum(S_CURSOR);

								*selectedMenuItemIndex = i;
							}

							if (mouseInput.button == SDL_BUTTON_LEFT &&
							    mouseInput.y >= yMenuItem && mouseInput.y < yMenuItem + hMenuItem)
							{
								// Act on menu item via name.
								if (mouseInput.x >= xMenuItemName && mouseInput.x < xMenuItemName + wMenuItemName)
								{
									action = true;
								}

								// Act on menu item via value.
								else if (mouseInput.x >= xMenuItemValue && mouseInput.x < xMenuItemValue + wMenuItemValue)
								{
									switch (menuItems[*selectedMenuItemIndex].id)
									{
									case MENU_ITEM_DISPLAY:
									case MENU_ITEM_SCALER:
									case MENU_ITEM_SCALING_MODE:
									{
										action = true;
										break;
									}
									case MENU_ITEM_MUSIC_VOLUME:
									{
										JE_playSampleNum(S_CURSOR);

										int value = (mouseInput.x - xMenuItemValue) * 255 / (wMenuItemValue - 1);
										tyrMusicVolume = MIN(MAX(0, value), 255);

										set_volume(tyrMusicVolume, fxVolume);
										break;
									}
									case MENU_ITEM_SOUND_VOLUME:
									{
										int value = (mouseInput.x - xMenuItemValue) * 255 / (wMenuItemValue - 1);
										fxVolume = MIN(MAX(0, value), 255);

										set_volume(tyrMusicVolume, fxVolume);

										JE_playSampleNum(S_CURSOR);
										break;
									}
									default:
										break;
									}
								}
							}

							break;
						}
					}
				}

				if (mouseInput.button == SDL_BUTTON_RIGHT)
				{
					JE_playSampleNum(S_SPRING);

					currentMenu = menuParents[currentMenu];
				}
			}
			else if (keyboardGetInput(&keyboardInput))
			{
				switch (keyboardInput.scancode)
				{
				case SDL_SCANCODE_UP:
				{
					JE_playSampleNum(S_CURSOR);

					*selectedMenuItemIndex = *selectedMenuItemIndex == 0
						? menuItemsCount - 1
						: *selectedMenuItemIndex - 1;
					break;
				}
				case SDL_SCANCODE_DOWN:
				{
					JE_playSampleNum(S_CURSOR);

					*selectedMenuItemIndex = *selectedMenuItemIndex == menuItemsCount - 1
						? 0
						: *selectedMenuItemIndex + 1;
					break;
				}
				case SDL_SCANCODE_LEFT:
				{
					switch (menuItems[*selectedMenuItemIndex].id)
					{
					case MENU_ITEM_MUSIC_VOLUME:
					{
						JE_playSampleNum(S_CURSOR);

						JE_changeVolume(&tyrMusicVolume, -8, &fxVolume, 0);
						break;
					}
					case MENU_ITEM_SOUND_VOLUME:
					{
						JE_changeVolume(&tyrMusicVolume, 0, &fxVolume, -8);

						JE_playSampleNum(S_CURSOR);
						break;
					}
					default:
						break;
					}
					break;
				}
				case SDL_SCANCODE_RIGHT:
				{
					switch (menuItems[*selectedMenuItemIndex].id)
					{
					case MENU_ITEM_MUSIC_VOLUME:
					{
						JE_playSampleNum(S_CURSOR);

						JE_changeVolume(&tyrMusicVolume, 8, &fxVolume, 0);
						break;
					}
					case MENU_ITEM_SOUND_VOLUME:
					{
						JE_changeVolume(&tyrMusicVolume, 0, &fxVolume, 8);

						JE_playSampleNum(S_CURSOR);
						break;
					}
					default:
						break;
					}
					break;
				}
				case SDL_SCANCODE_SPACE:
				case SDL_SCANCODE_RETURN:
				{
					action = true;
					break;
				}
				case SDL_SCANCODE_ESCAPE:
				{
					JE_playSampleNum(S_SPRING);

					currentMenu = menuParents[currentMenu];
					break;
				}
				default:
					break;
				}
			}

			if (action)
			{
				const MenuItemId selectedMenuItemId = menuItems[*selectedMenuItemIndex].id;

				switch (selectedMenuItemId)
				{
				case MENU_ITEM_DONE:
				{
					JE_playSampleNum(S_SELECT);

					currentMenu = menuParents[currentMenu];
					break;
				}
				case MENU_ITEM_GRAPHICS:
				{
					JE_playSampleNum(S_SELECT);

					menuParents[MENU_GRAPHICS] = currentMenu;
					currentMenu = MENU_GRAPHICS;
					selectedMenuItemIndexes[currentMenu] = 0;
					break;
				}
				case MENU_ITEM_SOUND:
				{
					JE_playSampleNum(S_SELECT);

					menuParents[MENU_SOUND] = currentMenu;
					currentMenu = MENU_SOUND;
					selectedMenuItemIndexes[currentMenu] = 0;
					break;
				}
				case MENU_ITEM_JUKEBOX:
				{
					JE_playSampleNum(S_SELECT);

					fade_black(10);

					jukebox();

					restart = true;
					break;
				}
				case MENU_ITEM_DESTRUCT:
				{
					JE_playSampleNum(S_SELECT);

					fade_black(10);

					JE_destructGame();

					restart = true;
					break;
				}

				case MENU_ITEM_DISPLAY:
					break;
					
				case MENU_ITEM_SCALER:
				{
					JE_playSampleNum(S_CLICK);

					currentPicker = selectedMenuItemId;
					pickerSelectedIndex = scaler;
					break;
				}
				case MENU_ITEM_SCALING_MODE:
				{
					JE_playSampleNum(S_CLICK);

					currentPicker = selectedMenuItemId;
					pickerSelectedIndex = scaling_mode;
					break;
				}
				case MENU_ITEM_MUSIC_VOLUME:
				{
					JE_playSampleNum(S_CLICK);

					music_disabled = !music_disabled;
					if (!music_disabled)
						restart_song();
					break;
				}
				case MENU_ITEM_SOUND_VOLUME:
				{
					samples_disabled = !samples_disabled;

					JE_playSampleNum(S_CLICK);
					break;
				}
				default:
					break;
				}
			}

			if (currentMenu == MENU_NONE)
			{
				fade_black(10);

				return;
			}
		}
		else
		{
			const MenuItem *selectedMenuItem = &menuItems[*selectedMenuItemIndex];

			// Handle picker interaction.

			bool action = false;

			MouseInput mouseInput;
			KeyboardInput keyboardInput;

			if (mouseGetInput(INPUT_ANY, &mouseInput))
			{
				const size_t pickerItemsCount = selectedMenuItem->getPickerItemsCount();

				// Find picker item that was hovered or clicked.
				if (mouseInput.x >= xMenuItemValue && mouseInput.x < xMenuItemValue + wMenuItemValue)
				{
					for (size_t i = 0; i < pickerItemsCount; ++i)
					{
						const int yPickerItem = yPicker + dyPickerItem * i;

						if (mouseInput.y >= yPickerItem && mouseInput.y < yPickerItem + hPickerItem)
						{
							if (pickerSelectedIndex != i)
							{
								JE_playSampleNum(S_CURSOR);

								pickerSelectedIndex = i;
							}

							// Act on picker item.
							if (mouseInput.button == SDL_BUTTON_LEFT &&
							    mouseInput.x >= xMenuItemValue && mouseInput.y < xMenuItemValue + wMenuItemName &&
							    mouseInput.y >= yPickerItem && mouseInput.y < yPickerItem + hPickerItem)
							{
								action = true;
							}
						}
					}
				}

				if (mouseInput.button == SDL_BUTTON_RIGHT)
				{
					JE_playSampleNum(S_SPRING);

					currentPicker = MENU_ITEM_NONE;
				}
			}
			else if (keyboardGetInput(&keyboardInput))
			{
				switch (keyboardInput.scancode)
				{
				case SDL_SCANCODE_UP:
				{
					JE_playSampleNum(S_CURSOR);

					const size_t pickerItemsCount = selectedMenuItem->getPickerItemsCount();

					pickerSelectedIndex = pickerSelectedIndex == 0
						? pickerItemsCount - 1
						: pickerSelectedIndex - 1;
					break;
				}
				case SDL_SCANCODE_DOWN:
				{
					JE_playSampleNum(S_CURSOR);

					const size_t pickerItemsCount = selectedMenuItem->getPickerItemsCount();

					pickerSelectedIndex = pickerSelectedIndex == pickerItemsCount - 1
						? 0
						: pickerSelectedIndex + 1;
					break;
				}
				case SDL_SCANCODE_SPACE:
				case SDL_SCANCODE_RETURN:
				{
					action = true;
					break;
				}
				case SDL_SCANCODE_ESCAPE:
				{
					JE_playSampleNum(S_SPRING);

					currentPicker = MENU_ITEM_NONE;
					break;
				}
				default:
					break;
				}
			}

			if (action)
			{
				JE_playSampleNum(S_CLICK);

				switch (selectedMenuItem->id)
				{
				case MENU_ITEM_DISPLAY:
				{
					if ((int)pickerSelectedIndex - 1 != fullscreen_display)
						reinit_fullscreen((int)pickerSelectedIndex - 1);
					break;
				}
				case MENU_ITEM_SCALER:
				{
					if (pickerSelectedIndex != scaler)
					{
						const int oldScaler = scaler;
						if (!init_scaler(pickerSelectedIndex) &&  // try new scaler
						    !init_scaler(oldScaler))              // revert on fail
						{
							exit(EXIT_FAILURE);
						}
					}
					break;
				}
				case MENU_ITEM_SCALING_MODE:
				{
					scaling_mode = (ScalingMode)pickerSelectedIndex;
					break;
				}
				default:
					break;
				}

				currentPicker = MENU_ITEM_NONE;
			}
		}
	}
}

int main(int argc, char *argv[])
{
    vgd::DisplayMode13h Display;
    vgd::Keyboard Keyboard;
    vgd::Mouse Mouse;
    vgd::Joystick Joystick;
    vgd::Sound SoundOutput;
    vgd::AudioMixer Mixer;
	vgd::UniquePtr<vgd::IMidi> MidiOutput;
	vgd::MidiPlayer MidiPlayer;

    bool displayInitialized = false;
    bool keyboardInitialized = false;
    bool mouseInitialized = false;
    bool joystickInitialized = false;
    bool soundInitialized = false;
    bool gameAudioInitialized = false;
	bool midiInitialized = false;

    auto Shutdown = [&]()
    {
		if (midiInitialized)
		{
			MidiPlayer.Stop();
			MidiPlayer.Shutdown();
			midiInitialized = false;
		}

		if (MidiOutput.Get())
		{
			MidiOutput->Shutdown();
			MidiOutput.Reset();
		}

        if (soundInitialized)
        {
            SoundOutput.Shutdown();
            soundInitialized = false;
        }

        if (gameAudioInitialized)
        {
            deinit_audio();
            gameAudioInitialized = false;
        }

        if (joystickInitialized)
        {
            Joystick.Shutdown();
            joystickInitialized = false;
        }

        if (mouseInitialized)
        {
            Mouse.Shutdown();
            mouseInitialized = false;
        }

        if (keyboardInitialized)
        {
            Keyboard.Shutdown();
            keyboardInitialized = false;
        }

        if (displayInitialized)
        {
            paletteShutdown();
            deinit_video();
            Display.Shutdown();
            displayInitialized = false;
        }
    };

    mt_srand(time(NULL));

    logInfo("%s", "");
    logInfo("Welcome to... >> %s %s <<", opentyrian_str, opentyrian_version);
    logInfo("%s", "");
    logInfo("Copyright (C) The OpenTyrian Development Team");
    logInfo("%s", "");
    logInfo("This program comes with ABSOLUTELY NO WARRANTY.");
    logInfo("This is free software, and you are welcome to redistribute it");
    logInfo("under certain conditions.  See the file COPYING for details.");
    logInfo("%s", "");

    loadConfiguration();
    loadSaves();

    xmas = xmas_time();

    JE_paramCheck(argc, argv);

    if (!findDataFiles())
    {
        logFatal("The Tyrian data files were not found. OpenTyrian requires the Tyrian v2.0/v2.1 data files.");
        return EXIT_FAILURE;
    }

    File file = dataFileOpen("tyrian.shp", "rb");
    Uint16 temp = fileReadU16(&file);
    fileClose(&file);

    if (temp == 11)
    {
        logFatal("The Tyrian v1.0/v1.1 data files were found. OpenTyrian requires the Tyrian v2.0/v2.1 data files.");
        return EXIT_FAILURE;
    }
    else if (temp == 13)
    {
        logFatal("The Tyrian 2000 data files were found. OpenTyrian requires the Tyrian v2.0/v2.1 data files.");
        return EXIT_FAILURE;
    }

    JE_scanForEpisodes();

    // ---------------------------------------------------------------------
    // Display
    // ---------------------------------------------------------------------

    if (!Display.Initialize())
    {
        logFatal("Unable to initialize VGA Mode 13h.");
        return EXIT_FAILURE;
    }

    displayInitialized = true;

    video_set_display(&Display);
    init_video();

    // ---------------------------------------------------------------------
    // Input devices
    // ---------------------------------------------------------------------

    if (!Keyboard.Initialize())
    {
        logFatal("Unable to initialize keyboard.");
        Shutdown();
        return EXIT_FAILURE;
    }

    keyboardInitialized = true;

    mouseInitialized = Mouse.Initialize();

    if (!mouseInitialized)
    {
        logWarn("No mouse device detected.");
    }

    has_mouse = mouseInitialized;

    if (mouseInitialized)
    {
        logInfo("Mouse initialized: %s", Mouse.GetDevicePath());
    }

    Joystick.SetDeadZone(12000);
    joystickInitialized = Joystick.Initialize();

    if (!joystickInitialized)
    {
        logInfo("No joystick device detected.");
    }

    keyboard_set_devices(&Keyboard, mouseInitialized ? &Mouse : NULL);
    joystick_set_devices(joystickInitialized ? &Joystick : NULL, &Keyboard);

    init_keyboard();
    init_joysticks();

    // ---------------------------------------------------------------------
    // Palette and game graphics
    // ---------------------------------------------------------------------

    paletteInitialize(&Display);
    loadPals();

    if (xmas && (!dataFileExists("tyrianc.shp") || !dataFileExists("voicesc.snd")))
    {
        xmas = false;
        logWarn("Christmas is missing.");
    }

    JE_loadMainShapeTables(xmas ? "tyrianc.shp" : "tyrian.shp");

    if (xmas && !xmas_prompt())
    {
        xmas = false;

        free_main_shape_tables();
        JE_loadMainShapeTables("tyrian.shp");
    }

    // ---------------------------------------------------------------------
    // Default options
    // ---------------------------------------------------------------------

    youAreCheating = false;
    smoothScroll = true;
    loadDestruct = false;

    // ---------------------------------------------------------------------
    // Audio
    // ---------------------------------------------------------------------

    if (!audio_disabled)
    {
        vgd::Sound::Configuration configuration;

        configuration.SampleRate = 11025;
        configuration.Channels = 2;
        configuration.BufferFrames = 512;

        if (!SoundOutput.Initialize(configuration))
        {
            logWarn("Unable to initialize audio output. Audio will be disabled.");
            audio_disabled = true;
        }
        else
        {
            soundInitialized = true;

            if (!Mixer.Initialize(SoundOutput.GetSampleRate(), SoundOutput.GetChannels()))
            {
                logWarn("Unable to initialize audio mixer. Audio will be disabled.");
                audio_disabled = true;
            }
            else
            {
                if (!Mixer.Attach(SoundOutput))
                {
                    logWarn("Unable to attach audio mixer. Audio will be disabled.");
                    audio_disabled = true;
                }
            }
        }

        if (audio_disabled)
        {
            if (soundInitialized)
            {
                SoundOutput.Shutdown();
                soundInitialized = false;
            }
        }
        else
        {
            loudness_set_audio(&Mixer, SoundOutput.GetSampleRate());

            if (init_audio())
            {
                gameAudioInitialized = true;
                loadSndFile(xmas);

                Mixer.Play();

                if (!SoundOutput.StartWorker())
                {
                    logWarn("Unable to start audio worker. Audio will be disabled.");

                    SoundOutput.Shutdown();
                    soundInitialized = false;

                    deinit_audio();
                    gameAudioInitialized = false;

                    audio_disabled = true;
                }
            }
            else
            {
                logWarn("Unable to initialize game audio.");
                SoundOutput.Shutdown();
                soundInitialized = false;
                audio_disabled = true;
            }
        }
    }
    else
    {
        logInfo("Audio is disabled.");
    }

	// ---------------------------------------------------------------------
	// MIDI
	// ---------------------------------------------------------------------

	if (!audio_disabled)
	{
		MidiOutput = vgd::UniquePtr<vgd::Midi>().MakeNewInstance();

		if (!MidiOutput->Initialize("/dev/sound/sequencer"))
		{
			logWarn("Hardware MIDI unavailable. Trying software MIDI.");

			MidiOutput = vgd::UniquePtr<vgd::MidiPcm>().MakeNewInstance();

			if (!MidiOutput->Initialize(0))
			{
				logWarn("Unable to initialize MIDI output.");
				MidiOutput.Reset();
			}
			else
			{
				MidiOutput->SetMixer(&Mixer);
			}
		}

		if (MidiOutput.Get())
		{
			if (MidiPlayer.Initialize(MidiOutput.Get()))
			{
				midiInitialized = true;
				loudness_set_midi_player(&MidiPlayer);
				logInfo("MIDI initialized.");
			}
			else
			{
				logWarn("Unable to initialize MIDI player.");
				MidiOutput->Shutdown();
				MidiOutput.Reset();
			}
		}
	}

    if (recordDemo)
    {
        logInfo("Game will be recorded.");
    }

    loadExtraShapes();

    JE_loadHelpText();

    if (isNetworkGame)
    {
#ifdef WITH_NETWORK
        if (network_init())
        {
            network_tyrian_halt(3, false);
        }
#else
        logFatal("OpenTyrian was compiled without networking support.");
        Shutdown();
        return EXIT_FAILURE;
#endif
    }

    // ---------------------------------------------------------------------
    // Main game loop
    // ---------------------------------------------------------------------

    bool doLogos = true;

    for (;;)
    {
        doLogos |= playDemo && !stoppedDemo;

        if (!isNetworkGame && doLogos)
        {
#ifdef NDEBUG
            intro_logos();
#endif
            doLogos = false;
        }

        JE_initPlayerData();
        JE_sortHighScores();

        playDemo = false;
        stoppedDemo = false;

        gameLoaded = false;
        jumpSection = false;

#ifdef WITH_NETWORK
        if (isNetworkGame)
        {
            networkStartScreen();
        }
        else
#endif
        {
            if (!titleScreen())
            {
                break;
            }
        }

        if (loadDestruct)
        {
            JE_destructGame();
            loadDestruct = false;
        }
        else
        {
            JE_main();

            if (trentWin)
            {
                break;
            }
        }
    }

    Shutdown();

    JE_tyrianHalt(0);

    return 0;
}
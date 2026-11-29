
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
#include "animlib.h"

#include "file.h"
#include "keyboard.h"
#include "logging.h"
#include "memreader.h"
#include "memwriter.h"
#include "nortsong.h"
#include "palette.h"
#include "video.hpp"

#include <assert.h>
#include <stdlib.h>
#include <string.h>

typedef struct FileHeader
{
    Uint16 pageCount;
    Uint32 recordCount;
} FileHeader;

typedef struct PageDescriptor
{
    Uint16 firstRecord;
    Uint16 recordCount;
    Uint16 recordsSize;
} PageDescriptor;

static void readFileHeader(FileHeader *fileHeader, File *file)
{
    Uint8 data[256];
    fileReadExactly(file, data, sizeof(data));

    MemReader reader = { data, sizeof(data), false };

    memReaderSkip(&reader, 6);
    fileHeader->pageCount = memReadU16(&reader);
    fileHeader->recordCount = memReadU32(&reader);
    memReaderSkip(&reader, 244);

    assert(reader.size == 0 && !reader.error);
}

static void readPalette(PaletteColor *palette, File *file)
{
    Uint8 data[4 * 256];
    fileReadExactly(file, data, sizeof(data));

    MemReader reader = { data, sizeof(data), false };

    for (size_t i = 0; i < 256; ++i)
    {
        palette[i].b = memReadU8(&reader);
        palette[i].g = memReadU8(&reader);
        palette[i].r = memReadU8(&reader);
        (void)memReadU8(&reader);
    }

    assert(reader.size == 0 && !reader.error);
}

static void readPageDescriptors(PageDescriptor *pageDescriptors, File *file)
{
    Uint8 data[6 * 256];
    fileReadExactly(file, data, sizeof(data));

    MemReader reader = { data, sizeof(data), false };

    for (size_t i = 0; i < 256; ++i)
    {
        pageDescriptors[i].firstRecord = memReadU16(&reader);
        pageDescriptors[i].recordCount = memReadU16(&reader);
        pageDescriptors[i].recordsSize = memReadU16(&reader);
    }

    assert(reader.size == 0 && !reader.error);
}

static void decodeRunSkipDump(MemWriter *writer, MemReader *reader)
{
    while (!reader->error)
    {
        Uint8 opCode = memReadU8(reader);

        if (opCode == 0)
        {
            Uint8 size = memReadU8(reader);
            Uint8 value = memReadU8(reader);
            memWriteFill(writer, value, size);
        }
        else if (opCode > 0x80)
        {
            Uint8 size = opCode - 0x80;
            memWriterSkip(writer, size);
        }
        else if (opCode < 0x80)
        {
            Uint8 size = opCode;
            memWriteRead(writer, reader, size);
        }
        else
        {
            Uint16 longOpCode = memReadU16(reader);

            if (longOpCode == 0)
            {
                return;
            }
            else if (longOpCode >= 0xC000)
            {
                Uint16 size = longOpCode - 0xC000;
                Uint8 value = memReadU8(reader);
                memWriteFill(writer, value, size);
            }
            else if (longOpCode < 0x8000)
            {
                Uint16 size = longOpCode;
                memWriterSkip(writer, size);
            }
            else
            {
                Uint16 size = longOpCode - 0x8000;
                memWriteRead(writer, reader, size);
            }
        }
    }
}

void playAnim(const char *filename, Uint8 startingFrame, Uint8 speed)
{
    File file;
    FileHeader fileHeader;
    PaletteColor palette[256];
    PageDescriptor pageDescriptors[256];
    Uint16 firstRecord = 0;
    Uint16 recordCount = 0;
    const size_t dataSize = 1 << 16;
    Uint8 *data = NULL;
    MemReader recordSizesReader = { 0 };
    MemReader recordsReader = { 0 };
    const size_t imageSize = 320 * 200;
    Uint8 *image = NULL;

    JE_clr256(VGAScreen);
    JE_showVGA();

    file = dataFileOpen(filename, "rb");

    if (file.error)
    {
        logWarn("Failed to open file '%s': %s", filename, fileGetError(&file));
        return;
    }

    readFileHeader(&fileHeader, &file);

    if (file.error)
        goto fail;

    readPalette(palette, &file);

    if (file.error)
        goto fail;

    readPageDescriptors(pageDescriptors, &file);

    if (file.error)
        goto fail;

    palette[0].r = 0;
    palette[0].g = 0;
    palette[0].b = 0;

    set_palette(palette, 0, 255);

    data = (Uint8 *)malloc(dataSize);

    if (data == NULL)
    {
        logError("Failed to allocate animation page buffer");
        goto fail;
    }

    image = (Uint8 *)calloc(imageSize, 1);

    if (image == NULL)
    {
        logError("Failed to allocate animation image buffer");
        goto fail;
    }

    for (Uint16 record = startingFrame; record < fileHeader.recordCount - 1; ++record)
    {
        setFrameCount(speed);

        if (record < firstRecord ||
            record - firstRecord >= recordCount)
        {
            for (size_t i = 0; i < fileHeader.pageCount; ++i)
            {
                PageDescriptor *pageDescriptor = &pageDescriptors[i];

                firstRecord = pageDescriptor->firstRecord;
                recordCount = pageDescriptor->recordCount;

                Uint16 recordsSize = pageDescriptor->recordsSize;

                if (record >= firstRecord &&
                    record - firstRecord < recordCount)
                {
                    fileSetPosition(&file, 0xB00 + (i << 16));

                    size_t pageSize = 8 + 2 * (size_t)recordCount + recordsSize;
                    size_t size = fileReadAtMost(&file, data, MIN(pageSize, dataSize));

                    MemReader pageReader = { data, size, size != pageSize };

                    memReaderSkip(&pageReader, 8);

                    recordSizesReader = memReaderSplit(&pageReader, 2 * (size_t)recordCount);
                    recordsReader = pageReader;

                    break;
                }
            }
        }

        while (record >= firstRecord && recordCount > 0)
        {
            firstRecord += 1;
            recordCount -= 1;

            Uint16 recordSize = memReadU16(&recordSizesReader);

            if (recordSizesReader.error)
                continue;

            MemReader recordReader = memReaderSplit(&recordsReader, recordSize);

            if (record > firstRecord)
                continue;

            (void)memReadU8(&recordReader);
            (void)memReadU8(&recordReader);
            (void)memReadU16(&recordReader);

            MemWriter imageWriter = { image, imageSize, false };
            decodeRunSkipDump(&imageWriter, &recordReader);

            assert(VGAScreen->w == 320 && VGAScreen->h == 200);

            for (size_t y = 0; y < 200; ++y)
            {
                memcpy(
                    (Uint8 *)VGAScreen->pixels + y * VGAScreen->pitch,
                    image + y * 320,
                    320);
            }

            JE_showVGA();
        }

        if (waitUntilGetInputOrElapsed())
            break;
    }

fail:
    free(image);
    free(data);

    if (file.error)
    {
        logError("Failed to read from file '%s': %s", filename, fileGetError(&file));
    }

    fileClose(&file);
}
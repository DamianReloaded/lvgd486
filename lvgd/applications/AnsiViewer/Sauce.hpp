
#ifndef SAUCE_HPP
#define SAUCE_HPP

#include "AnsiTypes.hpp"

#include <string.h>

namespace ansi
{

inline bool StripSauce(vgd::Vector<uint8_t>& data, SauceInfo& sauce)
{
    int size = data.Size();

    if (size < 128)
    {
        sauce.DataSize = size;
        return false;
    }

    const uint8_t* record = data.Data() + size - 128;

    if (memcmp(record, "SAUCE00", 7) != 0)
    {
        sauce.DataSize = size;
        return false;
    }

    uint8_t dataType = record[94];
    uint8_t fileType = record[95];
    uint16_t width = ReadLE16(record + 96);
    uint16_t height = ReadLE16(record + 98);
    uint8_t comments = record[104];

    int metadataSize = 128 + (comments ? 5 + comments * 64 : 0);
    int dataEnd = size - metadataSize;

    if (dataEnd < 0)
    {
        sauce.DataSize = size;
        return false;
    }

    if (comments)
    {
        int commentStart = size - 128 - comments * 64 - 5;

        if (commentStart < 0 ||
            memcmp(data.Data() + commentStart, "COMNT", 5) != 0)
        {
            sauce.DataSize = size;
            return false;
        }
    }

    if (dataEnd > 0 && data[dataEnd - 1] == 0x1A)
        --dataEnd;

    sauce.DataSize = dataEnd;

    if (dataType == 1 && (fileType == 0 || fileType == 1 ||
                          fileType == 2 || fileType == 4 ||
                          fileType == 5))
    {
        if (width > 0 && width <= 4096) sauce.Width = width;
        if (height > 0 && height <= 4096) sauce.Height = height;
    }

    sauce.Flags = record[105];
    return data.Resize(dataEnd);
}

}

#endif

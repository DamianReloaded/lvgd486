#ifndef ANSI_FILE_HPP
#define ANSI_FILE_HPP

#include "AnsiParser.hpp"

#include <stdio.h>
#include <string.h>

namespace ansi {

inline bool LoadFile(const char *filename, vgd::Vector<uint8_t> &data) {
  FILE *file = fopen(filename, "rb");

  if (!file)
    return false;

  if (fseek(file, 0, SEEK_END) != 0) {
    fclose(file);
    return false;
  }

  long length = ftell(file);

  if (length < 0 || length > INT_MAX || fseek(file, 0, SEEK_SET) != 0) {
    fclose(file);
    return false;
  }

  if (!data.Resize((int)length)) {
    fclose(file);
    return false;
  }

  if (length > 0 &&
      fread(data.Data(), 1, (size_t)length, file) != (size_t)length) {
    fclose(file);
    return false;
  }

  fclose(file);
  return true;
}

inline int DetectWidth(const uint8_t *data, int size) {
  AnsiScreen screen(4096, 25);

  if (!screen.IsValid())
    return 80;

  AnsiParser parser(screen);
  parser.Parse(data, (size_t)size);

  vgd::Vector<int> frequencies;

  if (!frequencies.Resize(4097))
    return 80;

  memset(frequencies.Data(), 0, (size_t)frequencies.Size() * sizeof(int));

  for (int y = 0; y < screen.GetHeight(); ++y) {
    int extent = screen.GetRowExtent(y);

    if (extent > 0 && extent <= 4096)
      ++frequencies[extent];
  }

  int bestWidth = 80;
  int bestFrequency = -1;

  for (int width = 80; width <= 4096; ++width) {
    int frequency = frequencies[width];

    if (frequency > bestFrequency ||
        (frequency == bestFrequency && frequency > 0 && width > bestWidth)) {
      bestFrequency = frequency;
      bestWidth = width;
    }
  }

  return bestWidth;
}

} // namespace ansi

#endif
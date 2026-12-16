constexpr uint16_t bg = 0x0885, white = 0xF7DF, aqua = 0x6719, gold = 0xFD89,
                   pink = 0xFC12, dull = 0x9D3A;
void txt(int x, int y, String s, uint16_t c, int z = 1) {
  screen.setTextSize(z);
  screen.setCursor(x, y);
  screen.setTextColor(c);
  screen.print(s);
}
// 5x7 uppercase Cyrillic columns
const char *letters = "АБВГДЕЖЗИЙКЛМНОПРСТУФХЦЧШЩЪЫЬЭЮЯ";
const byte glyph[][5] = {
    {126, 9, 9, 9, 126},     {127, 73, 73, 73, 49}, {127, 73, 73, 73, 54},
    {127, 1, 1, 1, 1},       {96, 62, 33, 63, 96},  {127, 73, 73, 73, 65},
    {119, 8, 127, 8, 119},   {34, 65, 73, 73, 54},  {127, 32, 16, 8, 127},
    {126, 33, 18, 9, 126},   {127, 8, 20, 34, 65},  {64, 62, 1, 1, 127},
    {127, 2, 12, 2, 127},    {127, 8, 8, 8, 127},   {62, 65, 65, 65, 62},
    {127, 1, 1, 1, 127},     {127, 9, 9, 9, 6},     {62, 65, 65, 65, 34},
    {1, 1, 127, 1, 1},       {7, 72, 72, 72, 63},   {28, 34, 127, 34, 28},
    {99, 20, 8, 20, 99},     {63, 32, 32, 63, 96},  {7, 8, 8, 8, 127},
    {127, 64, 127, 64, 127}, {63, 32, 63, 32, 127}, {1, 127, 72, 72, 48},
    {127, 72, 48, 0, 127},   {127, 72, 72, 72, 48}, {34, 65, 73, 73, 62},
    {127, 8, 62, 65, 62},    {70, 41, 25, 9, 127}};
void ru(int x, int y, const char *s, uint16_t color) {
  while (*s) {
    if (*s == ' ') {
      s++;
      x += 5;
      continue;
    }
    for (int n = 0; n < 32; n++)
      if (!strncmp(s, letters + 2 * n, 2)) {
        for (int i = 0; i < 5; i++)
          for (int j = 0; j < 7; j++)
            if (glyph[n][i] & (1 << j))
              screen.drawPixel(x + i, y + j, color);
        break;
      }
    s += 2;
    x += 6;
  }
}

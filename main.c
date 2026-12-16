#include "./lib/SMSlib.h" // we're including the library with the functions we will use
#include "./build/bank2.h"

// USEFUL OPTIMIZATIONS
// '& 31' has the same effect as '% 32' but is much faster! (it wraps e.g. 32 back to 0)
// '>> 3' is identical to '/ 8' but is much faster! (bitwise right shift operator)

#define BG_TILES 0
#define SPRITE_TILES 256
#define MAP_WIDTH 66
#define MAP_HEIGHT 66
#define STARTX 0 // Start tile col X
#define STARTY 0 // (MAP_HEIGHT - 24)  // Start tile row Y

unsigned char scrollx = 0;
unsigned char scrolly = 8;
unsigned char map_col_left = STARTX;
unsigned char map_col_right;
unsigned char map_row_up = STARTY;
unsigned char map_row_down = (STARTY + 28);
unsigned int next_col;
unsigned int next_row;
unsigned char vram_col = 0;
unsigned char vram_row = 0;
unsigned char speedx = 5;
unsigned char speedy = 5;
unsigned int col_buffer[28];  // hold a column of tilemap (to be used inside SMS_loadTileMapColumn for fast drawing)
unsigned int row_buffer[32];  // hold a row of tilemap (to be used inside SMS_loadTileMap for fast drawing)
signed char step_x = 0;       // accumulator to check when to load a new column
signed char step_y = 0;       // accumulator to check when to load a new row
unsigned char update_col = 0; // boolean, used to trigger column update
unsigned char update_row = 0; // boolean, used to trigger row update
unsigned char init_h = 0;     // boolean, signal first horizontal movement
unsigned char init_v = 0;     // boolean, signal first vertical movement

void updateColBuffer(void)
{
  for (unsigned char i = 0; i < 28; i++)
  {
    col_buffer[(vram_row + i) % 28] = level0__tilemap__bin[(map_row_up + i) * MAP_WIDTH + next_col];
  }
}

void updateRowBuffer(void)
{
  for (unsigned char i = 0; i < 32; i++)
  {
    row_buffer[(vram_col + i) % 32] = level0__tilemap__bin[next_row * MAP_WIDTH + map_col_left + i];
  }
}

void drawScreen(void)
{
  // draw the screen column by column
  for (vram_col; vram_col < 32; vram_col++)
  {
    next_col = map_col_left;
    next_row = map_row_up;
    updateColBuffer();
    SMS_loadTileMapColumn(vram_col, 0, col_buffer, 28);
    scrollx += 8;
    map_col_left++;
  }
  scrollx = 0;
  vram_col = 0;
}

void loadGameAssets(void)
{
  SMS_loadTiles(level0__tiles__bin, BG_TILES, level0__tiles__bin_size);
  SMS_loadBGPalette(level0__palette__bin);
  drawScreen();
}

void main(void)
{
  unsigned int ks;
  loadGameAssets();
  map_col_left = STARTX;
  map_col_right = map_col_left + 32;
  SMS_VDPturnOnFeature(VDPFEATURE_LEFTCOLBLANK); // hide the leftmost column
  SMS_setBGScrollX(-scrollx);
  SMS_setBGScrollY(scrolly);
  SMS_displayOn();
  for (;;)
  {
    ks = SMS_getKeysStatus();
    if ((ks & PORT_A_KEY_RIGHT) && (map_col_right < MAP_WIDTH - 1))
    {
      // required if no horizontal movement ever happened yet
      if (!init_h)
      {
        init_h = 1;
        next_col = map_col_right;
        update_col = 1;
      }
      // if we moved the opposite direction in previous frame, time to update the column
      if (next_col == map_col_left)
      {
        update_col = 1;
        next_col = map_col_right;
      }
      scrollx += speedx;
      step_x += speedx;
    }
    else if ((ks & PORT_A_KEY_LEFT) && (map_col_left > 0))
    {
      // required if no horizontal movement ever happened yet
      if (!init_h)
      {
        init_h = 1;
        next_col = map_col_left;
        update_col = 1;
      }
      // if we moved the opposite direction in previous frame, time to update the column
      if (next_col == map_col_right)
      {
        update_col = 1;
        next_col = map_col_left;
      }
      scrollx -= speedx;
      step_x -= speedx;
    }
    // we need a new column on the right
    if (step_x >= 8)
    {
      map_col_left++;
      map_col_right++;
      next_col = map_col_right;
      vram_col++;
      vram_col = vram_col % 32; // keep vram_col within [0,31]
      update_col = 1;
      step_x -= 8;              // how many pixels are we in the current column?
    }
    // we need a new column on the left
    else if (step_x <= -8)
    {
      // check against underflow (i.e. 0 - 1 = 255 for unsigned char)
      map_col_left--;
      map_col_right--;
      next_col = map_col_left;
      vram_col--;
      vram_col = vram_col % 32; // keep vram_col within [0,31]
      update_col = 1;
      step_x += 8;              // how many pixels are we in the current column?
    }
    if (update_col) updateColBuffer();

    if ((ks & PORT_A_KEY_DOWN) && (map_row_down < MAP_HEIGHT - 1))
    {
      // required if no vertical movement ever happened yet
      if (!init_v)
      {
        init_v = 1;
        next_row = map_row_down;
        update_row = 1;
      }
      // if we moved the opposite direction in previous frame, time to update the row
      if (next_row == map_row_up)
      {
        update_row = 1;
        next_row = map_row_down;
      }
      scrolly += speedy;
      scrolly = scrolly % 224; // enforce scrolly to be [0, 223]
      step_y += speedy;
    }
    // we need a new row on the bottom
    if (step_y >= 8)
    {
      map_row_up++;
      map_row_down++;
      next_row = map_row_down;
      vram_row++;
      vram_row = vram_row % 28;         // keep vram_row within [0,27]
      update_row = 1;
      step_y -= 8;                      // how many pixels are we in the current row?
    }
    if (update_row) updateRowBuffer();

    SMS_waitForVBlank();
    if (update_col)
    {
      SMS_loadTileMapColumn(vram_col, 0, col_buffer, 28);
      update_col = 0;
    }
    if (update_row)
    {
      SMS_loadTileMap(0, vram_row, row_buffer, 32 * 2);
      update_row = 0;
    }

    SMS_setBGScrollX(-scrollx);
    SMS_setBGScrollY(scrolly);
  }
}

SMS_EMBED_SEGA_ROM_HEADER(9999, 0);
SMS_EMBED_SDSC_HEADER_AUTO_DATE(1, 0, "umbe1987", "scrolling demo", "test");

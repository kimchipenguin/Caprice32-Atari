/* Caprice32 - Atari port: on-screen keyboard (included by atari.c)

   The CPC 464 keyboard below the picture, laid out like the one of the
   libretro core. The window grows by its height; in full screen the CPC
   picture moves up. F3 opens and closes it. Click a key with
   the mouse, or select it with the cursor keys and press it with Return or
   Space. SHIFT and CTRL stay down until the next key has been pressed, or
   until they are clicked again.

   The panel is painted straight onto the screen surface when it changes:
   the video plugins only write the lines of the CPC picture.
*/

#define VK_W        384
#define VK_H        98
#define VK_MIN_HOLD 3    // pictures a key stays down, so that the CPC sees it

#define VK_SHIFT    -1   // entries of vk_keys that are not a CPC_xxx
#define VK_CTRL     -2

// small legends: \1 up, \2 left, \3 down, \4 right, \5 pound
typedef struct {
   short width, key;
   const char *text, *shifted;
} t_vk_key;

static const t_vk_key vk_keys[] = {
   { 21, CPC_ESC, "ESC" }, { 18, CPC_1, "1", "!" }, { 18, CPC_2, "2", "\"" },
   { 18, CPC_3, "3", "#" }, { 18, CPC_4, "4", "$" }, { 18, CPC_5, "5", "%" },
   { 18, CPC_6, "6", "&" }, { 18, CPC_7, "7", "'" }, { 18, CPC_8, "8", "(" },
   { 18, CPC_9, "9", ")" }, { 18, CPC_0, "0", "_" }, { 18, CPC_MINUS, "-", "=" },
   { 18, CPC_POWER, "^", "\5" }, { 18, CPC_CLR, "CLR" }, { 19, CPC_DEL, "DEL" },
   { 18, CPC_F7, "F7" }, { 18, CPC_F8, "F8" }, { 18, CPC_F9, "F9" }, { 0 },

   { 32, CPC_TAB, "TAB" }, { 18, CPC_q, "Q" }, { 18, CPC_w, "W" },
   { 18, CPC_e, "E" }, { 18, CPC_r, "R" }, { 18, CPC_t, "T" },
   { 18, CPC_y, "Y" }, { 18, CPC_u, "U" }, { 18, CPC_i, "I" },
   { 18, CPC_o, "O" }, { 18, CPC_p, "P" }, { 18, CPC_AT, "@", "|" },
   { 18, CPC_LBRACKET, "[", "{" }, { 29, CPC_RETURN, "RET" },
   { 18, CPC_F4, "F4" }, { 18, CPC_F5, "F5" }, { 18, CPC_F6, "F6" }, { 0 },

   { 38, CPC_CAPSLOCK, "CAPS" }, { 18, CPC_a, "A" }, { 18, CPC_s, "S" },
   { 18, CPC_d, "D" }, { 18, CPC_f, "F" }, { 18, CPC_g, "G" },
   { 18, CPC_h, "H" }, { 18, CPC_j, "J" }, { 18, CPC_k, "K" },
   { 18, CPC_l, "L" }, { 18, CPC_COLON, ":", "*" },
   { 18, CPC_SEMICOLON, ";", "+" }, { 18, CPC_RBRACKET, "]", "}" },
   { 23, CPC_RETURN, "RET" },
   { 18, CPC_F1, "F1" }, { 18, CPC_F2, "F2" }, { 18, CPC_F3, "F3" }, { 0 },

   { 48, VK_SHIFT, "SHIFT" }, { 18, CPC_z, "Z" }, { 18, CPC_x, "X" },
   { 18, CPC_c, "C" }, { 18, CPC_v, "V" }, { 18, CPC_b, "B" },
   { 18, CPC_n, "N" }, { 18, CPC_m, "M" }, { 18, CPC_COMMA, ",", "<" },
   { 18, CPC_PERIOD, ".", ">" }, { 18, CPC_BACKSLASH, "\\", "`" },
   { 18, CPC_SLASH, "/", "?" }, { 33, VK_SHIFT, "SHIFT" },
   { 18, CPC_F0, "F0" }, { 18, CPC_CUR_UP, "\1" }, { 18, CPC_FPERIOD, "F." }, { 0 },

   { 38, VK_CTRL, "CTRL" }, { 36, CPC_COPY, "COPY" }, { 168, CPC_SPACE, "SPACE" },
   { 65, CPC_ENTER, "ENTER" }, { 18, CPC_CUR_LEFT, "\2" },
   { 18, CPC_CUR_DOWN, "\3" }, { 18, CPC_CUR_RIGHT, "\4" }, { 0 }
};

#define VK_COUNT ((int)(sizeof(vk_keys) / sizeof(vk_keys[0])))

// 5x7 letters for the legends too wide for the 8x8 font
static const struct {
   char c;
   byte row[7];
} vk_font[] = {
   { 'A', { 0x0e,0x11,0x11,0x1f,0x11,0x11,0x11 } },
   { 'B', { 0x1e,0x11,0x11,0x1e,0x11,0x11,0x1e } },
   { 'C', { 0x0e,0x11,0x10,0x10,0x10,0x11,0x0e } },
   { 'D', { 0x1e,0x11,0x11,0x11,0x11,0x11,0x1e } },
   { 'E', { 0x1f,0x10,0x10,0x1e,0x10,0x10,0x1f } },
   { 'F', { 0x1f,0x10,0x10,0x1e,0x10,0x10,0x10 } },
   { 'H', { 0x11,0x11,0x11,0x1f,0x11,0x11,0x11 } },
   { 'I', { 0x0e,0x04,0x04,0x04,0x04,0x04,0x0e } },
   { 'L', { 0x10,0x10,0x10,0x10,0x10,0x10,0x1f } },
   { 'N', { 0x11,0x19,0x19,0x15,0x13,0x13,0x11 } },
   { 'O', { 0x0e,0x11,0x11,0x11,0x11,0x11,0x0e } },
   { 'P', { 0x1e,0x11,0x11,0x1e,0x10,0x10,0x10 } },
   { 'R', { 0x1e,0x11,0x11,0x1e,0x14,0x12,0x11 } },
   { 'S', { 0x0f,0x10,0x10,0x0e,0x01,0x01,0x1e } },
   { 'T', { 0x1f,0x04,0x04,0x04,0x04,0x04,0x04 } },
   { 'Y', { 0x11,0x11,0x0a,0x04,0x04,0x04,0x04 } },
   { 1,   { 0x04,0x0e,0x15,0x04,0x04,0x04,0x04 } },
   { 2,   { 0x00,0x04,0x08,0x1f,0x08,0x04,0x00 } },
   { 3,   { 0x04,0x04,0x04,0x04,0x15,0x0e,0x04 } },
   { 4,   { 0x00,0x04,0x02,0x1f,0x02,0x04,0x00 } },
   { 5,   { 0x06,0x09,0x08,0x1e,0x08,0x08,0x1f } }
};

static bool vk_open;
static bool vk_shift, vk_ctrl;   // latched
static int vk_sel;               // selected key
static int vk_down = -1;         // key held down in the CPC matrix, or -1
static int vk_frames;            // pictures since it went down
static bool vk_let_go;           // released by the user, still to be released
static int vk_sc;                // scancode holding the key, 0 = none
static bool vk_mouse;            // the mouse button holds the key
static bool vk_swallow[ATARI_KEYS];
static short vk_x[VK_COUNT], vk_y[VK_COUNT];
static bool vk_dirty;            // paint the panel again
static SDL_Surface *vk_screen;   // while painting
static int vk_px, vk_py;         // the panel on the screen
static int vk_zx, vk_zy;         // screen pixels per panel pixel

static bool st_dirty = true;     // paint the status bar again
static int st_down = -1;         // icon the mouse button went down on
static int st_pick = -1;         // icon clicked, still to be acted on
static Uint32 st_pointer_until;  // full screen: pointer visible until then
static Uint32 st_clear_at;       // full screen: wipe the border then, 0 = no

static void vk_place (void)
{
   int x = 2, y = 3;

   for (int n = 0; n < VK_COUNT; n++) {
      vk_x[n] = x;
      vk_y[n] = y;
      if (vk_keys[n].width) {
         x += vk_keys[n].width + 3;
      } else {
         x = 2;
         y += 19;
      }
   }
}

/* --- painting ---------------------------------------------------------- */

static Uint32 vk_colour (int r, int g, int b)
{
   return SDL_MapRGB(vk_screen->format, r, g, b);
}

// where the panel is: below the picture, or at the foot of a small screen
static void vk_locate (void)
{
   vk_screen = SDL_GetVideoSurface();
   vk_zx = dwXScale; // 2 with the double width render styles
   vk_zy = video_yscale();
   vk_px = (vk_screen->w - VK_W * vk_zx) / 2;
   vk_py = video_top() + CPC_VISIBLE_SCR_HEIGHT * vk_zy;
   if (vk_py > vk_screen->h - (VK_H + VIDEO_STATUS_H) * vk_zy) {
      vk_py = vk_screen->h - (VK_H + VIDEO_STATUS_H) * vk_zy;
   }
}

// panel coordinates
static void vk_fill (int x, int y, int w, int h, Uint32 colour)
{
   SDL_Rect r;

   r.x = vk_px + x * vk_zx;
   r.y = vk_py + y * vk_zy;
   r.w = w * vk_zx;
   r.h = h * vk_zy;
   SDL_FillRect(vk_screen, &r, colour);
}

static void vk_bits (int x, int y, unsigned bits, int width, Uint32 colour)
{
   for (int n = 0; n < width; n++) {
      if (bits & (1 << (width - 1 - n))) {
         vk_fill(x + n, y, 1, 1, colour);
      }
   }
}

static void vk_legend (int x, int y, int width, const char *s, Uint32 colour)
{
   int len = strlen(s);
   bool small = (len > 2) || ((byte)s[0] < 32);

   x += (width - (small ? len * 6 - 1 : len * 8 - 1)) / 2;
   for (; *s; s++, x += small ? 6 : 8) {
      if (small) {
         for (int g = 0; g < (int)(sizeof(vk_font) / sizeof(vk_font[0])); g++) {
            if (vk_font[g].c == *s) {
               for (int row = 0; row < 7; row++) {
                  vk_bits(x, y + 5 + row, vk_font[g].row[row], 5, colour);
               }
               break;
            }
         }
      } else {
         for (int row = 0; row < FNT_CHAR_HEIGHT; row++) {
            vk_bits(x, y + 4 + row, bFont[*s - FNT_MIN_CHAR + row * FNT_CHARS], 8, colour);
         }
      }
   }
}

static void vk_paint (void)
{
   Uint32 black = vk_colour(0, 0, 0);
   Uint32 white = vk_colour(255, 255, 255);
   Uint32 grey = vk_colour(128, 128, 128);
   Uint32 yellow = vk_colour(255, 255, 0);
   Uint32 red = vk_colour(255, 0, 0);

   vk_fill(0, 0, VK_W, VK_H, black);
   for (int n = 0; n < VK_COUNT; n++) {
      const t_vk_key *k = &vk_keys[n];
      if (!k->width) {
         continue;
      }
      bool latched = ((k->key == VK_SHIFT) && vk_shift) || ((k->key == VK_CTRL) && vk_ctrl);
      Uint32 face = (latched || (n == vk_down)) ? red : grey;
      Uint32 ink = white;
      if (n == vk_sel) {
         vk_fill(vk_x[n] - 1, vk_y[n] - 1, k->width + 2, 18, yellow);
         if (face == grey) {
            face = yellow;
            ink = black;
         }
      }
      vk_fill(vk_x[n] + (n == vk_sel), vk_y[n] + (n == vk_sel),
         k->width - 2 * (n == vk_sel), 16 - 2 * (n == vk_sel), face);
      vk_legend(vk_x[n], vk_y[n], k->width,
         (vk_shift && k->shifted) ? k->shifted : k->text, ink);
   }
}

// In full screen SDL draws the mouse pointer into the picture itself, and
// copying the CPC lines to the screen wipes it: take it off before and put
// it back after each update.
static bool st_pointer_wanted (void)
{
   return CPC.scr_window || vk_open || ((int)(st_pointer_until - SDL_GetTicks()) > 0);
}

static void atari_vkbd_pointer (bool show)
{
   if (!CPC.scr_window && st_pointer_wanted()) {
      SDL_ShowCursor(show ? SDL_ENABLE : SDL_DISABLE);
   }
}

/* --- status bar -------------------------------------------------------- */

// 3" disk and cassette, one word per line, leftmost pixel in the top bit
static const unsigned short st_disk[12] = {
   0xfff, 0xc03, 0xc03, 0xfff, 0xf9f, 0xf0f, 0xf0f, 0xf9f, 0xfff, 0xdfb, 0xdfb, 0xfff
};
static const unsigned st_tape[12] = {
   0x3ffff, 0x20001, 0x2fffd, 0x2ffff, 0x2cff3, 0x2cff3,
   0x2fffd, 0x20001, 0x20001, 0x23ff1, 0x24009, 0x3ffff
};

static void st_letter (int x, char c, Uint32 colour)
{
   for (int row = 0; row < FNT_CHAR_HEIGHT; row++) {
      vk_bits(x, 3 + row, bFont[c - FNT_MIN_CHAR + row * FNT_CHARS], 8, colour);
   }
}

// the screen line the status bar starts on; after vk_locate()
static int st_top (void)
{
   int y = video_top() + CPC_VISIBLE_SCR_HEIGHT * vk_zy + (vk_open ? VK_H * vk_zy : 0);

   if (y > vk_screen->h - VIDEO_STATUS_H * vk_zy) {
      y = vk_screen->h - VIDEO_STATUS_H * vk_zy;
   }
   return y;
}

// the icon at a screen position, -1 if none
static int st_icon_at (int x, int y)
{
   if (!video_yscale() || !SDL_GetVideoSurface()) {
      return -1;
   }
   vk_locate();
   y -= st_top();
   if ((x < vk_px) || (y < 0) || (y >= VIDEO_STATUS_H * vk_zy)) {
      return -1;
   }
   x = (x - vk_px) / vk_zx;
   if ((x >= 4) && (x < 32)) return 0;
   if ((x >= 38) && (x < 66)) return 1;
   if ((x >= 71) && (x < 96)) return 2;
   return -1;
}

// the pointer is needed to click: always visible in a window, in full
// screen for a few seconds after the mouse has moved
static void st_pointer (void)
{
   static int mx = -1, my = -1;
   int x, y;

   SDL_GetMouseState(&x, &y);
   if ((x != mx) || (y != my)) {
      if (mx >= 0) {
         st_pointer_until = SDL_GetTicks() + 3000;
      }
      mx = x;
      my = y;
   }
   int want = st_pointer_wanted() ? SDL_ENABLE : SDL_DISABLE;
   if (SDL_ShowCursor(SDL_QUERY) != want) {
      SDL_ShowCursor(want);
   }
}

// below the picture and the keyboard; painted when something was changed
static void atari_status_draw (void)
{
   static int shown = -1, shown_fps = -1;
   int fps = CPC.scr_fps ? (int)dwFPS : -1; // F10
   int state = (driveA.tracks ? 1 : 0) | (driveB.tracks ? 2 : 0) | (pbTapeImage ? 4 : 0);

   if ((!st_dirty && (state == shown) && (fps == shown_fps)) || !video_yscale()) {
      return;
   }
   vk_locate();
   vk_py = st_top();

   Uint32 blue = vk_colour(128, 192, 255);
   Uint32 grey = vk_colour(128, 128, 128);

   atari_vkbd_pointer(false);
   vk_fill(0, 0, VK_W, VIDEO_STATUS_H, vk_colour(0, 0, 0));
   for (int n = 0; n < 2; n++) { // drive A and B
      Uint32 colour = (state & (1 << n)) ? blue : grey;
      for (int row = 0; row < 12; row++) {
         vk_bits(6 + n * 34, 1 + row, st_disk[row], 12, colour);
      }
      st_letter(20 + n * 34, 'A' + n, colour);
   }
   for (int row = 0; row < 12; row++) {
      vk_bits(74, 1 + row, st_tape[row], 18, (state & 4) ? blue : grey);
   }
   if (fps >= 0) { // the speed, at the right end
      char text[20];
      snprintf(text, sizeof(text), "%dFPS %d%%", fps, fps * 100 / 50);
      int x = VK_W - 6 - 8 * (int)strlen(text);
      for (const char *s = text; *s; s++, x += 8) {
         st_letter(x, *s, vk_colour(255, 255, 255));
      }
   }
   SDL_UpdateRect(vk_screen, vk_px, vk_py, VK_W * vk_zx, VIDEO_STATUS_H * vk_zy);
   atari_vkbd_pointer(true);
   shown = state;
   shown_fps = fps;
   st_dirty = false;
}

// after a picture: paint the panel if it has changed
static void atari_vkbd_draw (void)
{
   // the AES may still draw after we are back in full screen from a dialog
   if (st_clear_at && ((int)(SDL_GetTicks() - st_clear_at) >= 0)) {
      SDL_Surface *screen = SDL_GetVideoSurface();
      st_clear_at = 0;
      if (!CPC.scr_window) {
         SDL_FillRect(screen, NULL, SDL_MapRGB(screen->format, 0, 0, 0));
         SDL_UpdateRect(screen, 0, 0, 0, 0);
         crtc_invalidate(0, CPC_VISIBLE_SCR_HEIGHT);
         vk_dirty = st_dirty = true;
      }
   }
   st_pointer();
   atari_status_draw();
   if (!vk_open || !vk_dirty) {
      return;
   }
   vk_locate();
   atari_vkbd_pointer(false);
   vk_paint();
   SDL_UpdateRect(vk_screen, vk_px, vk_py, VK_W * vk_zx, VK_H * vk_zy);
   atari_vkbd_pointer(true);
   vk_dirty = false;
}

/* --- keys -------------------------------------------------------------- */

static void vk_release (void)
{
   if (vk_down >= 0) {
      atari_matrix((byte)cpc_kbd[0][vk_keys[vk_down].key], false);
      vk_down = -1;
      vk_shift = vk_ctrl = false; // used up
      atari_restore_modifiers();
      vk_dirty = true;
   }
   vk_let_go = false;
}

static void vk_press (int n)
{
   int key = vk_keys[n].key;

   vk_dirty = true;
   if (CPC.paused) {
      return;
   }
   if ((key == VK_SHIFT) || (key == VK_CTRL)) {
      if (key == VK_SHIFT) {
         vk_shift = !vk_shift;
      } else {
         vk_ctrl = !vk_ctrl;
      }
      atari_restore_modifiers();
      return;
   }
   if (vk_down >= 0) { // the one before is still waiting to be released
      bool shift = vk_shift, ctrl = vk_ctrl;
      vk_release();
      vk_shift = shift;
      vk_ctrl = ctrl;
   }
   vk_down = n;
   vk_frames = 0;
   vk_let_go = false;
   // the matrix position is in the low byte, the same key in every layout
   atari_matrix((byte)cpc_kbd[0][key], true);
   atari_restore_modifiers();
}

static void vk_let_key_go (void)
{
   vk_sc = 0;
   vk_mouse = false;
   if (vk_down >= 0) {
      vk_let_go = true;
      if (vk_frames >= VK_MIN_HOLD) {
         vk_release();
      }
   }
}

// once per emulated picture, drawn or skipped
static void atari_vkbd_frame (void)
{
   if (vk_down >= 0) {
      vk_frames++;
      if (vk_let_go && (vk_frames >= VK_MIN_HOLD)) {
         vk_release();
      }
   }
}

// forget everything held, e.g. after a dialog or a reset
static void atari_vkbd_release_all (void)
{
   vk_release();
   vk_shift = vk_ctrl = false;
   vk_sc = 0;
   vk_mouse = false;
   memset(vk_swallow, 0, sizeof(vk_swallow));
   vk_dirty = true;
   st_dirty = true;
   atari_restore_modifiers();
}

// after a video mode switch the surface is new
static void atari_vkbd_redraw (void)
{
   vk_dirty = true;
   st_dirty = true;
   if (vk_open) {
      SDL_ShowCursor(SDL_ENABLE);
   }
}

static void atari_video_reset (void);

static void atari_vkbd_toggle (void)
{
   if (!vk_open && !video_yscale()) {
      atari_osd("No keyboard in this display style");
      return;
   }
   vk_open = !vk_open;
   atari_vkbd_release_all();
   if (vk_open) {
      vk_place();
   }
   video_extra = VIDEO_STATUS_H + (vk_open ? VK_H : 0);
   atari_video_reset(); // make room, or give it back
   if (vk_open) {
      SDL_ShowCursor(SDL_ENABLE);
   }
}

// the key in the next row (dir = -1 or 1) nearest to the selected one
static int vk_row_step (int from, int dir)
{
   int centre = vk_x[from] + vk_keys[from].width / 2;
   int y = vk_y[from] + dir * 19;
   int best = from, best_d = 1000;

   if (y < 3) y = 3 + 4 * 19;
   if (y > 3 + 4 * 19) y = 3;
   for (int n = 0; n < VK_COUNT; n++) {
      if (vk_keys[n].width && (vk_y[n] == y)) {
         int d = abs(vk_x[n] + vk_keys[n].width / 2 - centre);
         if (d < best_d) {
            best_d = d;
            best = n;
         }
      }
   }
   return best;
}

// left or right in the row, wrapping round
static int vk_side_step (int from, int dir)
{
   int n = from + dir;

   if ((n >= 0) && (n < VK_COUNT) && vk_keys[n].width) {
      return n;
   }
   for (n = from; (n - dir >= 0) && (n - dir < VK_COUNT) && vk_keys[n - dir].width; n -= dir) {
   }
   return n;
}

// an Atari key; true if it belongs to the keyboard on screen
static bool atari_vkbd_key (int sc, bool down)
{
   if (!down) {
      if (!vk_swallow[sc]) {
         return false;
      }
      vk_swallow[sc] = false;
      if (sc == vk_sc) {
         vk_let_key_go();
      }
      return true;
   }
   if (!vk_open) {
      return false;
   }
   switch (sc) {
      case SC_UP:     vk_sel = vk_row_step(vk_sel, -1); break;
      case SC_DOWN:   vk_sel = vk_row_step(vk_sel, 1); break;
      case SC_LEFT:   vk_sel = vk_side_step(vk_sel, -1); break;
      case SC_RIGHT:  vk_sel = vk_side_step(vk_sel, 1); break;
      case SC_RETURN:
      case SC_KPENTER:
      case SC_SPACE:
         if (!vk_swallow[sc]) {
            vk_sc = sc;
            vk_press(vk_sel);
         }
         break;
      default:
         return false;
   }
   vk_swallow[sc] = true;
   vk_dirty = true;
   return true;
}

// left mouse button; x and y are on the screen surface
static void atari_vkbd_mouse (int x, int y, bool down)
{
   if (!down) {
      if ((st_down >= 0) && (st_icon_at(x, y) == st_down)) {
         st_pick = st_down;
      }
      st_down = -1;
      if (vk_mouse) {
         vk_let_key_go();
      }
      return;
   }
   if ((st_down = st_icon_at(x, y)) >= 0) {
      return;
   }
   if (!vk_open || !SDL_GetVideoSurface()) {
      return;
   }
   vk_locate();
   if ((x < vk_px) || (y < vk_py)) {
      return;
   }
   x = (x - vk_px) / vk_zx;
   y = (y - vk_py) / vk_zy;
   for (int n = 0; n < VK_COUNT; n++) {
      if (vk_keys[n].width && (x >= vk_x[n]) && (x < vk_x[n] + vk_keys[n].width)
            && (y >= vk_y[n]) && (y < vk_y[n] + 16)) {
         vk_sel = n;
         vk_mouse = true;
         vk_press(n);
         break;
      }
   }
}

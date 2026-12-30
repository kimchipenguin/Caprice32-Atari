/* Caprice32 - Atari specifics (ARAnyM, Falcon/CT60, MiNT SDL)

   Included by cap32.cpp near its end (it needs the CPC key tables and
   the emulator functions there). Parts:
   - keyboard: Atari keys to the CPC keyboard matrix (below)
   - GEM: menu bar, file selector, full screen switch, keys in a window
   - frameskip and short on-screen messages

   Keyboard

   SDL on the Atari reports the IKBD scancode of every key. A CPC key is
   found in two ways:
   - fixed keys (cursor, keypad, Return, Esc ...) by scancode
   - character keys by the character TOS assigns to the scancode in the
     active keyboard layout (Keytbl), unshifted or shifted, so a German
     keyboard types the same symbols as printed on its keys.
   Alt combinations (German @ [ ] { } \) come from the TOS alt tables
   when the _AKP cookie says they exist.

   On release the CPC key set on press is released again, whatever the
   modifiers do in between.
*/

#include <mint/osbind.h>
#include <mint/ostruct.h>
#include <mint/cookie.h>

extern t_CPC CPC;

// Atari scancodes
#define SC_ESC        0x01
#define SC_BACKSPACE  0x0e
#define SC_TAB        0x0f
#define SC_RETURN     0x1c
#define SC_CONTROL    0x1d
#define SC_LSHIFT     0x2a
#define SC_RSHIFT     0x36
#define SC_ALT        0x38
#define SC_CAPSLOCK   0x3a
#define SC_F1         0x3b
#define SC_F10        0x44
#define SC_CLRHOME    0x47
#define SC_SPACE      0x39
#define SC_UP         0x48
#define SC_LEFT       0x4b
#define SC_RIGHT      0x4d
#define SC_DOWN       0x50
#define SC_INSERT     0x52
#define SC_DELETE     0x53
#define SC_UNDO       0x61
#define SC_HELP       0x62
#define SC_KP0        0x70
#define SC_KPPOINT    0x71
#define SC_KPENTER    0x72

#define ATARI_KEYS    0x80
#define NO_KEY        0xff

// fixed scancode -> CPC key; -1 = look the character up
static const short atari_fixed_keys[][2] = {
   { SC_ESC,       CPC_ESC },
   { SC_BACKSPACE, CPC_DEL },
   { SC_TAB,       CPC_TAB },
   { SC_RETURN,    CPC_RETURN },
   { SC_CAPSLOCK,  CPC_CAPSLOCK },
   { SC_UP,        CPC_CUR_UP },
   { SC_DOWN,      CPC_CUR_DOWN },
   { SC_LEFT,      CPC_CUR_LEFT },
   { SC_RIGHT,     CPC_CUR_RIGHT },
   { SC_INSERT,    CPC_COPY },
   { SC_DELETE,    CPC_CLR },
   { SC_CLRHOME,   CPC_CLR },
   { SC_KP0,       CPC_F0 },
   { 0x6d,         CPC_F1 },
   { 0x6e,         CPC_F2 },
   { 0x6f,         CPC_F3 },
   { 0x6a,         CPC_F4 },
   { 0x6b,         CPC_F5 },
   { 0x6c,         CPC_F6 },
   { 0x67,         CPC_F7 },
   { 0x68,         CPC_F8 },
   { 0x69,         CPC_F9 },
   { SC_KPPOINT,   CPC_FPERIOD },
   { SC_KPENTER,   CPC_ENTER },
   { 0, 0 }
};

// character -> CPC key
static const short atari_char_keys[][2] = {
   { '&', CPC_AMPERSAND }, { '*', CPC_ASTERISK }, { '@', CPC_AT },
   { '`', CPC_BACKQUOTE }, { '\\', CPC_BACKSLASH }, { ':', CPC_COLON },
   { ',', CPC_COMMA }, { '"', CPC_DBLQUOTE }, { '$', CPC_DOLLAR },
   { '=', CPC_EQUAL }, { '!', CPC_EXCLAMATN }, { '>', CPC_GREATER },
   { '#', CPC_HASH }, { '[', CPC_LBRACKET }, { '{', CPC_LCBRACE },
   { '(', CPC_LEFTPAREN }, { '<', CPC_LESS }, { '-', CPC_MINUS },
   { '%', CPC_PERCENT }, { '.', CPC_PERIOD }, { '|', CPC_PIPE },
   { '+', CPC_PLUS }, { 0x9c, CPC_POUND }, { '^', CPC_POWER },
   { '?', CPC_QUESTION }, { '\'', CPC_QUOTE }, { ']', CPC_RBRACKET },
   { '}', CPC_RCBRACE }, { ')', CPC_RIGHTPAREN }, { ';', CPC_SEMICOLON },
   { '/', CPC_SLASH }, { ' ', CPC_SPACE }, { '_', CPC_UNDERSCORE },
   { 0, 0 }
};

// CPC key codes (matrix code + MOD_CPC_xxx) per scancode
static dword atari_key_normal[ATARI_KEYS];
static dword atari_key_shift[ATARI_KEYS];
static dword atari_key_alt[ATARI_KEYS];
static dword atari_key_altshift[ATARI_KEYS];
static bool atari_key_fixed[ATARI_KEYS];  // fixed key: modifiers pass through
static byte atari_quit_scancode;          // the key that gives 'q'
static byte atari_open_scancode;          // the key that gives 'o'

// what each scancode pressed, for the release
static dword atari_key_held[ATARI_KEYS];
static bool atari_shift_l, atari_shift_r, atari_control, atari_alt;

static int atari_char_to_cpc (unsigned char c)
{
   if ((c >= '0') && (c <= '9')) {
      return CPC_0 + (c - '0');
   }
   if ((c >= 'A') && (c <= 'Z')) {
      return CPC_A + (c - 'A');
   }
   if ((c >= 'a') && (c <= 'z')) {
      return CPC_a + (c - 'a');
   }
   for (int n = 0; atari_char_keys[n][0]; n++) {
      if (atari_char_keys[n][0] == c) {
         return atari_char_keys[n][1];
      }
   }
   return -1;
}

static dword atari_cpc_code (int cpc_idx)
{
   return (cpc_idx < 0) ? NO_KEY : cpc_kbd[CPC.keyboard][cpc_idx];
}

// alt tables: pairs of scancode, character, ended by 0
static void atari_read_alt_table (const unsigned char *tab, dword *dest)
{
   if (!tab) {
      return;
   }
   for (; tab[0]; tab += 2) {
      if (tab[0] < ATARI_KEYS) {
         dest[tab[0]] = atari_cpc_code(atari_char_to_cpc(tab[1]));
      }
   }
}

static void atari_kbd_init (void)
{
   _KEYTAB *kt = (_KEYTAB *)Keytbl(KT_NOCHANGE, KT_NOCHANGE, KT_NOCHANGE);
   const unsigned char *unshift = (const unsigned char *)kt->unshift;
   const unsigned char *shift = (const unsigned char *)kt->shift;
   long akp;
   int n;

   for (n = 0; n < ATARI_KEYS; n++) {
      atari_key_normal[n] = atari_cpc_code(atari_char_to_cpc(unshift[n]));
      atari_key_shift[n] = atari_cpc_code(atari_char_to_cpc(shift[n]));
      atari_key_alt[n] = NO_KEY;
      atari_key_altshift[n] = NO_KEY;
      atari_key_fixed[n] = false;
      atari_key_held[n] = NO_KEY;
      if (unshift[n] == 'q') {
         atari_quit_scancode = n;
      }
      if (unshift[n] == 'o') {
         atari_open_scancode = n;
      }
   }
   if (Getcookie(C__AKP, &akp) == C_FOUND) {
      atari_read_alt_table((const unsigned char *)kt->alt, atari_key_alt);
      atari_read_alt_table((const unsigned char *)kt->altshift, atari_key_altshift);
   }
   for (n = 0; atari_fixed_keys[n][0]; n++) {
      int sc = atari_fixed_keys[n][0];
      atari_key_normal[sc] = atari_key_shift[sc] = atari_cpc_code(atari_fixed_keys[n][1]);
      atari_key_fixed[sc] = true;
   }
   if (!atari_quit_scancode) {
      atari_quit_scancode = 0x10;
   }
   if (!atari_open_scancode) {
      atari_open_scancode = 0x18;
   }
}

// emulator functions; codes from the CAP32_KEYS list
static dword atari_emu_key (int sc)
{
   if (atari_control) {
      if (sc == atari_quit_scancode) return CAP32_EXIT;
      if (sc == atari_open_scancode) return CAP32_LOADDRVA; // Control+O: file selector
      if (sc == SC_F1 + 2) return CAP32_TAPEPLAY;   // Control+F3
      if (sc == SC_F1 + 7) return CAP32_JOY;        // Control+F8
      return 0;
   }
   switch (sc) {
      case SC_F1:     return CAP32_FULLSCRN;
      case SC_F1 + 1: return CAP32_FRAMESKIP;       // F2
      case SC_F1 + 2: return CAP32_KEYBOARD;        // F3
      case SC_F1 + 4: return CAP32_RESET;           // F5
      case SC_F1 + 8: return CAP32_SPEED;           // F9
      case SC_F10:    return CAP32_FPS;
   }
   return 0;
}

// keyboard joystick emulation (Control+F8): cursor keys, fire on the
// keys at the Z and X positions
static dword atari_joy_key (int sc)
{
   switch (sc) {
      case SC_UP:    return cpc_kbd[CPC.keyboard][CPC_J0_UP];
      case SC_DOWN:  return cpc_kbd[CPC.keyboard][CPC_J0_DOWN];
      case SC_LEFT:  return cpc_kbd[CPC.keyboard][CPC_J0_LEFT];
      case SC_RIGHT: return cpc_kbd[CPC.keyboard][CPC_J0_RIGHT];
      case 0x2c:     return cpc_kbd[CPC.keyboard][CPC_J0_FIRE1];
      case 0x2d:     return cpc_kbd[CPC.keyboard][CPC_J0_FIRE2];
   }
   return NO_KEY;
}

static void atari_matrix (byte code, bool down)
{
   if (down) {
      keyboard_matrix[code >> 4] &= ~bit_values[code & 7];
   } else {
      keyboard_matrix[code >> 4] |= bit_values[code & 7];
   }
}

static void atari_restore_modifiers (void);
static void atari_auto_cancel (void);
// video.cpp
extern int video_extra;
int video_yscale (void);
int video_top (void);

#include "atari_vkbd.c"

// put CPC SHIFT and CONTROL back to what the Atari and on-screen keys say
static void atari_restore_modifiers (void)
{
   atari_matrix(0x25, atari_shift_l || atari_shift_r || vk_shift);
   atari_matrix(0x27, atari_control || vk_ctrl);
}

static bool atari_modifier (int sc, bool down)
{
   switch (sc) {
      case SC_LSHIFT:  atari_shift_l = down; break;
      case SC_RSHIFT:  atari_shift_r = down; break;
      case SC_CONTROL: atari_control = down; break;
      case SC_ALT:     atari_alt = down; return true;
      default:         return false;
   }
   if (!CPC.paused) {
      atari_restore_modifiers();
   }
   return true;
}

#ifdef ATARI_KEYLOG
// list the CPC keys held in the matrix (row/bit as hex, 25 = SHIFT, 27 = CONTROL)
static void atari_log_matrix (void)
{
   fprintf(stderr, "   matrix:");
   for (int row = 0; row < 10; row++) {
      for (int bit = 0; bit < 8; bit++) {
         if (!(keyboard_matrix[row] & bit_values[bit])) {
            fprintf(stderr, " %x%x", row, bit);
         }
      }
   }
   fprintf(stderr, "\n");
}
#endif

static dword atari_key_event2 (int sc, bool down);

// returns the emulator function to run (on release), else NO_KEY
static dword atari_key_event (int sc, bool down)
{
   dword ret = atari_key_event2(sc, down);
#ifdef ATARI_KEYLOG
   atari_log_matrix();
#endif
   return ret;
}

static dword atari_key_event2 (int sc, bool down)
{
   dword cpc_key;

#ifdef ATARI_KEYLOG
   fprintf(stderr, "key %s sc=%02x mod=%04x\n", down ? "down" : "up  ", sc, (int)SDL_GetModState());
#endif
   sc &= 0x7f;
   if (atari_modifier(sc, down)) {
      return NO_KEY;
   }
   if (down) {
      atari_auto_cancel(); // a key stops the auto start
   }
   if (down && atari_alt && sc == SC_RETURN) { // Alt+Return: window <-> full screen
      atari_key_held[sc] = CAP32_FULLSCRN;     // done when Return is released
      return NO_KEY;
   }
   if (atari_vkbd_key(sc, down)) {
      return NO_KEY;
   }
   if (!down) {
      cpc_key = atari_key_held[sc];
      atari_key_held[sc] = NO_KEY;
      if (cpc_key & MOD_EMU_KEY) {
         return cpc_key;
      }
      if (((byte)cpc_key != NO_KEY) && (!CPC.paused)) {
         atari_matrix((byte)cpc_key, false);
         atari_restore_modifiers();
      }
      return NO_KEY;
   }

   if (atari_key_held[sc] != NO_KEY) { // auto repeat of a held key
      return NO_KEY;
   }
   cpc_key = atari_emu_key(sc);
   if (!cpc_key && CPC.joysticks) {
      cpc_key = atari_joy_key(sc);
      if (cpc_key == NO_KEY) {
         cpc_key = 0;
      }
   }
   if (!cpc_key) {
      bool shift = atari_shift_l || atari_shift_r;
      if (atari_alt) {
         cpc_key = shift ? atari_key_altshift[sc] : atari_key_alt[sc];
      } else {
         cpc_key = shift ? atari_key_shift[sc] : atari_key_normal[sc];
      }
      if ((byte)cpc_key == NO_KEY) {
         return NO_KEY;
      }
      if (atari_key_fixed[sc]) { // cursor etc.: SHIFT gives COPY cursor
         cpc_key &= ~MOD_CPC_SHIFT;
         if (shift) {
            cpc_key |= MOD_CPC_SHIFT;
         }
      }
      if (atari_control) {
         cpc_key |= MOD_CPC_CTRL;
      }
   }
   atari_key_held[sc] = cpc_key;
   if ((cpc_key & MOD_EMU_KEY) || CPC.paused) {
      return NO_KEY;
   }
   atari_matrix((byte)cpc_key, true);
   atari_matrix(0x25, (cpc_key & MOD_CPC_SHIFT) != 0);
   atari_matrix(0x27, (cpc_key & MOD_CPC_CTRL) != 0);
   return NO_KEY;
}

// release every CPC key, e.g. after a dialog took the keyboard
static void atari_release_all (void)
{
   for (int n = 0; n < ATARI_KEYS; n++) {
      atari_key_held[n] = NO_KEY;
   }
   atari_shift_l = atari_shift_r = atari_control = atari_alt = false;
   atari_vkbd_release_all();
   memset(keyboard_matrix, 0xff, sizeof(keyboard_matrix));
}


/* ------------------------------------------------------------------------
   On-screen messages and frameskip
   ------------------------------------------------------------------------ */

#define FRAMESKIP_AUTO 4
#define AUTO_SKIP_MAX  4      // auto: draw at least every 5th frame

static char atari_osd_text[40];
static dword atari_osd_until;     // SDL_GetTicks() when the message goes
static dword atari_frame_ideal;   // auto frameskip: when this frame is due
static int atari_skipped;         // frames skipped in a row

static void atari_osd (const char *text)
{
   strncpy(atari_osd_text, text, sizeof(atari_osd_text) - 1);
   atari_osd_until = SDL_GetTicks() + 2000;
}

static const char *atari_frameskip_name (void)
{
   static const char *names[] = {
      "Frameskip off", "Frameskip 1", "Frameskip 2", "Frameskip 3", "Frameskip auto"
   };
   return names[atari_frameskip];
}

// after a frame: put the message (if any) on the picture just finished
static void atari_draw_osd (void)
{
   if (atari_osd_text[0]) {
      if ((int)(SDL_GetTicks() - atari_osd_until) >= 0) {
         atari_osd_text[0] = 0;
      } else {
         print((dword *)back_surface->pixels + CPC.scr_line_offs * (CPC.scr_fps && !video_yscale() ? 12 : 1),
            atari_osd_text, true);
      }
   }
}

// after a frame: decide whether the next one is drawn
static void atari_auto_frame (void);

// write changed disks once the motor has stopped
static void atari_save_disks (void)
{
   t_drive *drive[2] = { &driveA, &driveB };

   for (int n = 0; n < 2; n++) {
      if (drive[n]->altered == 1) {
         int r = dsk_flush(drive[n]);
         if (r) {
            atari_osd(r < 0 ? (n ? "Cannot save disk B" : "Cannot save disk A")
               : (n ? "Disk B saved" : "Disk A saved"));
         }
      }
   }
}

static void atari_frame_done (void)
{
   dword now = SDL_GetTicks();

   if (!FDC.motor) {
      atari_save_disks();
   }
   atari_vkbd_frame();
   atari_auto_frame();
   atari_frame_ideal += dwTicksOffset; // 20 ms at normal speed
   if ((int)(now - atari_frame_ideal) > 200 || (int)(atari_frame_ideal - now) > 200) {
      atari_frame_ideal = now; // far off (pause, dialog, speed limit off): start again
   }
   if (atari_frameskip == 0) {
      iSkipRender = 0;
   } else if (atari_frameskip == FRAMESKIP_AUTO) {
      // skip while the emulation is more than a frame behind the clock (a
      // frame is always finished a little after its start time)
      iSkipRender = ((int)(now - atari_frame_ideal) > (int)dwTicksOffset) && (atari_skipped < AUTO_SKIP_MAX);
   } else {
      iSkipRender = atari_skipped < atari_frameskip;
   }
   atari_skipped = iSkipRender ? atari_skipped + 1 : 0;
}

static void atari_set_frameskip (int n)
{
   atari_frameskip = n;
   atari_skipped = 0;
   iSkipRender = 0;
   atari_osd(atari_frameskip_name());
}


/* ------------------------------------------------------------------------
   GEM
   SDL uses its "xbios" driver under plain TOS: it owns the whole screen
   and the keyboard. Under a multitasking AES (MiNT + XaAES/MyAES, as in
   ARAnyM) it uses its "gem" driver: the CPC runs in a window, with our
   menu bar.

   The AES reports key presses but no releases, so SDL's GEM driver can
   only guess when a key goes up. A handler in the TOS keyboard vector
   (atari_ikbd.S) sees every press and release instead; key events are
   made from that while SDL's own are filtered out. This part and the
   menu code follow the sz81 Atari port.
   ------------------------------------------------------------------------ */

#include <gem.h>
#include <support.h>
#include <signal.h>
extern "C" {
#include "recent.h" // the list behind File / Open recent
}

#define ATARI_VERSION "0.36"

static int atari_aes_state = -1;  // -1 = not checked, 0 = absent, 1 = present

static void atari_aes_exit (void)
{
   appl_exit();
}

static bool atari_gem_driver (void)
{
   char driver[16];

   return SDL_VideoDriverName(driver, sizeof(driver)) && !strcmp(driver, "gem");
}

static bool atari_aes_available (void)
{
   if (atari_aes_state < 0) {
      if (atari_gem_driver()) { // SDL has registered with the AES
         atari_aes_state = 1;
      } else {
         atari_aes_state = appl_init() >= 0;
         if (atari_aes_state) {
            atexit(atari_aes_exit);
         }
      }
   }
   return atari_aes_state;
}

/* --- keyboard vector hook --------------------------------------------- */

extern "C" {
   extern char ikbd_hook_start[], ikbd_hook_end[], ikbd_hook_old[];
   extern char ikbd_hook_handler[], ikbd_hook_down[], ikbd_hook_hit[];
   extern long ikbd_term_old;
   void ikbd_term_stub(void);
   long ikbd_remove_super(void);
}

#define HOOK_OFF(sym) ((sym) - ikbd_hook_start)

static char *hook_mem;                  // copy of the handler block
static volatile unsigned char *kdown, *khit;
static long *kbdvec;
static long hook_handler;               // our handler in hook_mem
static int hook_active, term_hooked, hook_mint;
static long hook_cpu;
static unsigned short hook_tos_version;

static long super_tos_version (void)
{
   char *sysbase = *(char **)0x4f2;
   char *os_beg = *(char **)(sysbase + 8);

   hook_tos_version = *(unsigned short *)(os_beg + 2);
   return 0;
}

static void flush_caches (void)
{
   // the handler was copied as data: write it back and drop stale code
#ifdef __mcoldfire__
   // ColdFire V4e: push every line of the 4 ways x 512 sets
   __asm__ volatile (
      "nop\n\t"
      "moveq #0,%%d0\n\t"
      "moveq #0,%%d1\n\t"
      "move.l %%d0,%%a0\n"
      "1:\tcpushl %%bc,(%%a0)\n\t"
      "lea 0x10(%%a0),%%a0\n\t"
      "addq.l #1,%%d1\n\t"
      "cmpi.w #512,%%d1\n\t"
      "bne.s 1b\n\t"
      "clr.l %%d1\n\t"
      "addq.l #1,%%d0\n\t"
      "move.l %%d0,%%a0\n\t"
      "cmpi.w #4,%%d0\n\t"
      "bne.s 1b\n\t"
      "nop" ::: "d0", "d1", "a0", "memory");
#else
   if (hook_cpu >= 40) {
      __asm__ volatile (".word 0xf4f8" ::: "memory");   // cpusha bc
   } else if (hook_cpu >= 20) {
      __asm__ volatile ("movec %%cacr,%%d0\n\t"
         "or.w #0x0808,%%d0\n\t"
         "movec %%d0,%%cacr" ::: "d0", "memory");
   }
#endif
}

static long super_install (void)
{
   *(long *)(hook_mem + HOOK_OFF(ikbd_hook_old)) = *kbdvec;
   flush_caches();
   *kbdvec = hook_handler;
   return 0;
}

// unlink our handler from the kbdvec chain (supervisor mode); also called
// by the etv_term stub
extern "C" long ikbd_remove_super (void)
{
   long *p = kbdvec;

   if (!hook_active) {
      return 0;
   }
   for (int n = 0; n < 32 && *p; n++) {
      if (*p == hook_handler) {
         *p = *(long *)(hook_mem + HOOK_OFF(ikbd_hook_old));
         hook_active = false;
         break;
      }
      long *x = (long *)(*p - 12); // XBRA header in front of a handler
      if (x[0] != 0x58425241L) {  // 'XBRA'
         break;
      }
      p = &x[2];
   }
   // plain TOS has one global etv_term (MiNT keeps one per process)
   if (term_hooked && !hook_mint) {
      *(long *)0x408 = ikbd_term_old;
      term_hooked = false;
   }
   return 0;
}

static void ikbd_remove (void)
{
   if (hook_active) {
      Supexec(ikbd_remove_super);
   }
   if (term_hooked) {
      Setexc(0x102, (void (*)())ikbd_term_old);
      term_hooked = false;
   }
   if (!hook_active && hook_mem) {
      Mfree(hook_mem);
      hook_mem = NULL;
   }
}

static void ikbd_on_signal (int sig)
{
   ikbd_remove();
   signal(sig, SIG_DFL);
   raise(sig);
}

static bool ikbd_install (void)
{
   long size = ikbd_hook_end - ikbd_hook_start, v;
   static const int sigs[] = { SIGBUS, SIGSEGV, SIGILL, SIGFPE, SIGABRT,
      SIGTERM, SIGINT, SIGQUIT, SIGHUP, SIGTRAP };

   Supexec(super_tos_version);
   if (hook_tos_version < 0x200) { // no kbdvec before TOS 2.0
      return false;
   }
   hook_cpu = 0;
   Getcookie(C__CPU, &hook_cpu);
   hook_mint = Getcookie(C_MiNT, &v) == C_FOUND;

   if (hook_mint) {
      hook_mem = (char *)Mxalloc(size, MX_PREFTTRAM | MX_MPROT | MX_GLOBAL);
   } else {
      hook_mem = (char *)Malloc(size);
   }
   if ((long)hook_mem <= 0) {
      hook_mem = NULL;
      return false;
   }
   memcpy(hook_mem, ikbd_hook_start, size);
   kdown = (volatile unsigned char *)(hook_mem + HOOK_OFF(ikbd_hook_down));
   khit = (volatile unsigned char *)(hook_mem + HOOK_OFF(ikbd_hook_hit));
   memset((void *)kdown, 0, 128);
   memset((void *)khit, 0, 128);
   hook_handler = (long)(hook_mem + HOOK_OFF(ikbd_hook_handler));
   kbdvec = (long *)Kbdvbase() - 1;

   // removal paths first, then the hook
   ikbd_term_old = (long)Setexc(0x102, (void (*)())ikbd_term_stub);
   term_hooked = true;
   atexit(ikbd_remove);
   for (int n = 0; n < (int)(sizeof(sigs) / sizeof(*sigs)); n++) {
      signal(sigs[n], ikbd_on_signal);
   }
   hook_active = true;
   Supexec(super_install);
   return true;
}

// wait (up to two seconds) until no key is held, so the key that opened a
// dialog cannot reach it
static void wait_keys_released (void)
{
   if (!hook_active) {
      return;
   }
   for (int tries = 0; tries < 100; tries++) {
      int sc;
      for (sc = 1; sc < 128 && !kdown[sc]; sc++);
      if (sc == 128) {
         break;
      }
      evnt_timer(20);
   }
}

// keys typed into the emulator are also queued by the BIOS and the AES:
// drop them, or a dialog starts by typing them
static void flush_keys (void)
{
   short msg[8], d, key;

   while (Bconstat(2)) {
      Bconin(2);
   }
   if (atari_aes_available()) {
      while (evnt_multi(MU_KEYBD | MU_TIMER, 0, 0, 0, 0, 0, 0, 0, 0,
         0, 0, 0, 0, 0, msg, 0, &d, &d, &d, &d, &key, &d) & MU_KEYBD);
   }
}

static unsigned char key_prev[128];      // key state at the previous pump

static int SDLCALL drop_sdl_keys (const SDL_Event *event)
{
   return event->type != SDL_KEYDOWN && event->type != SDL_KEYUP;
}

static bool is_modifier (int sc)
{
   return sc == SC_LSHIFT || sc == SC_RSHIFT || sc == SC_CONTROL ||
      sc == SC_ALT || sc == SC_CAPSLOCK;
}

static void push_key (int sc, bool pressed)
{
   SDL_Event event;

   memset(&event, 0, sizeof(event));
   event.type = pressed ? SDL_KEYDOWN : SDL_KEYUP;
   event.key.state = pressed ? SDL_PRESSED : SDL_RELEASED;
   event.key.keysym.scancode = sc;
   event.key.keysym.sym = SDLK_UNKNOWN;
   SDL_PushEvent(&event); // bypasses the event filter
}

// key changes since the last pump as SDL key events: modifier presses
// first and modifier releases last, so Shift+key reaches the CPC with
// SHIFT; a key pressed and released between two pumps gives both events
static void ikbd_pump (void)
{
   unsigned char now[128], hit[128];
   bool focus = (SDL_GetAppState() & SDL_APPINPUTFOCUS) != 0;
   int sc;

   for (sc = 0; sc < 128; sc++) {
      now[sc] = kdown[sc] ? 1 : 0;
      hit[sc] = khit[sc] ? 1 : 0;
      khit[sc] = 0;
      if (!focus) { // keys typed into other windows are not ours
         now[sc] = hit[sc] = 0;
      }
   }
   for (sc = 1; sc < 128; sc++) {
      if (is_modifier(sc) && hit[sc]) {
         if (key_prev[sc]) push_key(sc, false);
         push_key(sc, true);
      }
   }
   for (sc = 1; sc < 128; sc++) {
      if (is_modifier(sc)) {
         continue;
      }
      if (hit[sc]) {
         if (key_prev[sc]) push_key(sc, false);
         push_key(sc, true);
         if (!now[sc]) push_key(sc, false);
      } else if (key_prev[sc] && !now[sc]) {
         push_key(sc, false);
      }
   }
   for (sc = 1; sc < 128; sc++) {
      if (is_modifier(sc) && !now[sc] && (key_prev[sc] || hit[sc])) {
         push_key(sc, false);
      }
   }
   memcpy(key_prev, now, sizeof(key_prev));
}

// after a dialog: the keys used in it are not for the CPC
static void ikbd_resync (void)
{
   if (!hook_active) {
      return;
   }
   for (int sc = 0; sc < 128; sc++) {
      khit[sc] = 0;
      key_prev[sc] = kdown[sc] ? 1 : 0;
   }
}

/* --- full screen ------------------------------------------------------- */

// Under the GEM driver the video subsystem is not restarted: SDL would
// leave the AES on the way and take the menu bar with it. A new video
// mode is enough to switch between window and full screen.
static void menu_reinstall (void);

// the screen has another size now: window <-> full screen, or the keyboard
static void atari_new_mode (void)
{
   if (atari_gem_driver()) {
      vid_plugin->unlock();
      vid_plugin->close();
      if (video_set_mode()) {
         fprintf(stderr, "video_set_mode() failed. Aborting.\n");
         exit(-1);
      }
      // full screen puts SDL's own empty menu bar in, and leaving it
      // removes that bar without bringing ours back
      if (CPC.scr_window) {
         menu_reinstall();
      }
   } else {
      SDL_Delay(20);
      video_shutdown();
      if (video_init()) {
         fprintf(stderr, "video_init() failed. Aborting.\n");
         exit(-1);
      }
   }
}

static void atari_toggle_fullscreen (void)
{
   audio_pause();
   CPC.scr_window = CPC.scr_window ? 0 : 1;
   atari_new_mode();
   atari_vkbd_redraw();
   audio_resume();
}

// move the window up if it would grow past the bottom of the desktop
static void atari_fit_window (int height)
{
   short w, owner = -1, d, x, y, ww, wh, ox, oy, ow, oh, dx, dy, dw, dh;

   for (w = 1; w < 64; w++) {
      owner = -1;
      if (wind_get(w, WF_OWNER, &owner, &d, &d, &d) && (owner == gl_apid)) {
         break;
      }
   }
   if (w == 64) {
      return;
   }
   wind_get(w, WF_CURRXYWH, &x, &y, &ww, &wh);
   wind_get(w, WF_WORKXYWH, &ox, &oy, &ow, &oh);
   wind_get(0, WF_WORKXYWH, &dx, &dy, &dw, &dh);
   int outer = wh - oh + height; // with title bar and border
   if (y + outer > dy + dh) {
      int top = dy + dh - outer;
      wind_set(w, WF_CURRXYWH, x, (top < dy) ? dy : top, ww, wh);
   }
}

// the keyboard was opened or closed (video_extra)
static void atari_video_reset (void)
{
   if (CPC.scr_window && atari_gem_driver()) {
      if (video_extra > VIDEO_STATUS_H) {
         atari_fit_window((CPC_VISIBLE_SCR_HEIGHT + video_extra) * video_yscale());
      }
      audio_pause();
      atari_new_mode();
      audio_resume();
   } else { // full screen: the same mode, the picture moves
      SDL_Surface *screen = SDL_GetVideoSurface();
      SDL_FillRect(screen, NULL, SDL_MapRGB(screen->format, 0, 0, 0));
      SDL_UpdateRect(screen, 0, 0, 0, 0);
      crtc_invalidate(0, CPC_VISIBLE_SCR_HEIGHT);
   }
}

/* --- file selector ----------------------------------------------------- */

static char atari_last_dir[_MAX_PATH + 1];  // DOS form, without a backslash at the end

static void dhst_add (const char *file); // atari_drop.c

static void atari_remember (const char *file); // atari_drop.c

static const char *atari_open_title = "Load disk, snapshot or tape";

// insert a disk or tape, or load a snapshot, and say so; false if it failed
static bool atari_insert (char *full)
{
   const char *name = strrchr(full, '\\');
   const char *what = media_load(full);
   char msg[40];

   name = name ? name + 1 : full;
   if (what) {
      atari_remember(full);
      snprintf(msg, sizeof(msg), "%s: %.24s", what, name);
   } else {
      snprintf(msg, sizeof(msg), "Cannot load %.24s", name);
   }
   atari_osd(msg);
   return what != NULL;
}

static void atari_open_file (void)
{
   char path[_MAX_PATH + 16], name[64] = "", full[_MAX_PATH + 80], *p;
   short button = 0, ok;
   bool gem = atari_gem_driver();
   bool was_fullscreen = gem && !CPC.scr_window;
   SDL_Event event;

   if (!atari_aes_available()) { // started from the AUTO folder
      atari_osd("No file selector without GEM");
      return;
   }
   audio_pause();
   if (was_fullscreen) { // the selector needs the desktop
      atari_toggle_fullscreen();
   }
   if (!gem) { // the XBIOS driver gives screen and keyboard back
      vid_plugin->unlock();
      video_shutdown();
   }
   wait_keys_released();
   flush_keys();

   if (!atari_last_dir[0]) { // start in the current folder
      atari_last_dir[0] = 'A' + Dgetdrv();
      atari_last_dir[1] = ':';
      Dgetpath(atari_last_dir + 2, 0);
      p = atari_last_dir + strlen(atari_last_dir);
      if (p > atari_last_dir && p[-1] == '\\') {
         p[-1] = 0;
      }
   }
   snprintf(path, sizeof(path), "%s\\*.*", atari_last_dir);

   if (gem) {
      SDL_ShowCursor(SDL_ENABLE);
   }
   wind_update(BEG_UPDATE);
   graf_mouse(ARROW, NULL);
   if (gl_ap_version >= 0x0130) { // fsel_exinput arrived with AES 1.3
      ok = fsel_exinput(path, name, &button, atari_open_title);
   } else {
      ok = fsel_input(path, name, &button);
   }
   wind_update(END_UPDATE);
   if (gem) {
      SDL_ShowCursor(SDL_DISABLE);
   }

   if (!gem) {
      if (video_init()) {
         fprintf(stderr, "video_init() failed. Aborting.\n");
         exit(-1);
      }
   }
   if (was_fullscreen) {
      atari_toggle_fullscreen();
      st_clear_at = SDL_GetTicks() + 500;
   }
   // keys were released while the AES had the keyboard
   while (SDL_PollEvent(&event));
   ikbd_resync();
   atari_release_all();
   audio_resume();

   if (!ok || !button || !name[0]) {
      return;
   }
   if ((p = strrchr(path, '\\')) != NULL) { // strip the wildcard
      *p = 0;
   }
   strncpy(atari_last_dir, path, sizeof(atari_last_dir) - 1);
   snprintf(full, sizeof(full), "%s\\%s", path, name);

   atari_insert(full);
}

// an icon of the status bar was clicked: 0 = drive A, 1 = drive B, 2 = tape
static void atari_open_icon (int icon)
{
   static const char *titles[] = {
      "Insert a disk into drive A", "Insert a disk into drive B", "Insert a tape"
   };
   const char *usual = atari_open_title;

   atari_open_title = titles[icon];
   media_drive = (icon == 1);
   atari_open_file();
   media_drive = 0;
   atari_open_title = usual;
}

/* --- menu bar ---------------------------------------------------------- */

enum {
   M_ROOT, M_BAR, M_ACTIVE, M_T_DESK, M_T_FILE, M_T_OPT, M_SCREEN,
   M_DESKBOX, M_ABOUT, M_DESKSEP, M_ACC1, M_ACC2, M_ACC3, M_ACC4, M_ACC5, M_ACC6,
   M_FILEBOX, M_OPEN, M_RECENT, M_FILESEP1, M_TAPE, M_FILESEP2, M_RESET, M_FILESEP3, M_QUIT,
   M_OPTBOX, M_FULLSCREEN, M_OPTSEP1, M_FPS, M_SPEED, M_JOY, M_KBD, M_MSEP, M_MACHINE,
   M_OPTSEP2,
   M_SKIP0, M_SKIP1, M_SKIP2, M_SKIP3, M_SKIPAUTO,
   M_MACHBOX, M_464, M_664, M_6128, // submenu, in the order of CPC.model
   M_COUNT
};

static OBJECT menu[M_COUNT];
static bool menu_shown;
static int menu_pick; // item waiting to be acted on, 0 if none

// only in our SDL build; weak so that a stock SDL still links (no menu bar then)
extern "C" void SDL_AtariGem_SetMessageHook(int (*hook)(const short *message))
   __attribute__((weak));

#define DESK_W 23
#define FILE_W 22
#define OPT_W  22
#define MACH_W 14

static char s_t_desk[] = " Caprice32 ";
static char s_t_file[] = " File ";
static char s_t_opt[] = " Options ";
static char s_about[DESK_W + 1], s_desksep[DESK_W + 1], s_acc[6][DESK_W + 1];
static char s_open[FILE_W + 1], s_tape[FILE_W + 1], s_reset[FILE_W + 1], s_quit[FILE_W + 1];
static char s_filesep[FILE_W + 1];
static char s_recent[FILE_W + 1];
static char s_fullscreen[OPT_W + 1], s_fps[OPT_W + 1], s_speed[OPT_W + 1], s_joy[OPT_W + 1],
   s_kbd[OPT_W + 1];
static char s_skip[5][OPT_W + 1], s_optsep[OPT_W + 1];
static char s_machine[OPT_W + 1], s_model[3][MACH_W + 1];
static bool menu_submenu; // the AES has attached the Machine submenu

static void menu_obj (int i, int next, int head, int tail, int type, int state,
   long spec, int x, int y, int w, int h)
{
   menu[i].ob_next = next;
   menu[i].ob_head = head;
   menu[i].ob_tail = tail;
   menu[i].ob_type = type;
   menu[i].ob_flags = OF_NONE;
   menu[i].ob_state = state;
   menu[i].ob_spec.index = spec;
   menu[i].ob_x = x;
   menu[i].ob_y = y;
   menu[i].ob_width = w;
   menu[i].ob_height = h;
}

// a menu entry: two spaces for the check mark, the text, the key at the right
static void menu_item (int i, int next, char *s, int w, int y, const char *text,
   const char *key)
{
   sprintf(s, "  %-*s%s ", w - 3 - (int)strlen(key), text, key);
   menu_obj(i, next, -1, -1, G_STRING, OS_NORMAL, 0, 0, y, w, 1);
   menu[i].ob_spec.free_string = s;
}

static void menu_separator (int i, int next, char *s, int w, int y)
{
   memset(s, '-', w);
   s[w] = 0;
   menu_obj(i, next, -1, -1, G_STRING, OS_DISABLED, 0, 0, y, w, 1);
   menu[i].ob_spec.free_string = s;
}

static void menu_title (int i, int next, char *s, int x)
{
   menu_obj(i, next, -1, -1, G_TITLE, OS_NORMAL, 0L, x, 0, strlen(s), 0x0301);
   menu[i].ob_spec.free_string = s;
}

// sizes in characters as in a resource file; rsrc_obfix makes pixels
static void menu_build (void)
{
   short x, y, w, h;
   char name[24];
   int i;
   int file_x = strlen(s_t_desk);
   int opt_x = file_x + strlen(s_t_file);

   menu_obj(M_ROOT, -1, M_BAR, M_SCREEN, G_IBOX, OS_NORMAL, 0L, 0, 0, 80, 25);
   menu_obj(M_BAR, M_SCREEN, M_ACTIVE, M_ACTIVE, G_BOX, OS_NORMAL, 0x00001100L, 0, 0, 80, 0x0201);
   menu_obj(M_ACTIVE, M_BAR, M_T_DESK, M_T_OPT, G_IBOX, OS_NORMAL, 0L, 2, 0,
      opt_x + strlen(s_t_opt), 0x0301);
   menu_title(M_T_DESK, M_T_FILE, s_t_desk, 0);
   menu_title(M_T_FILE, M_T_OPT, s_t_file, file_x);
   menu_title(M_T_OPT, M_ACTIVE, s_t_opt, opt_x);
   menu_obj(M_SCREEN, M_ROOT, M_DESKBOX, M_MACHBOX, G_IBOX, OS_NORMAL, 0L, 0, 0x0301, 80, 19);

   menu_obj(M_DESKBOX, M_FILEBOX, M_ABOUT, M_ACC6, G_BOX, OS_NORMAL, 0x00FF1100L, 2, 0, DESK_W, 8);
   menu_item(M_ABOUT, M_DESKSEP, s_about, DESK_W, 0, "About Caprice32...", "");
   menu_separator(M_DESKSEP, M_ACC1, s_desksep, DESK_W, 1);
   for (i = 0; i < 6; i++) {
      sprintf(name, "Desk Accessory %d", i + 1);
      menu_item(M_ACC1 + i, i < 5 ? M_ACC1 + i + 1 : M_DESKBOX, s_acc[i], DESK_W, 2 + i, name, "");
   }

   menu_obj(M_FILEBOX, M_OPTBOX, M_OPEN, M_QUIT, G_BOX, OS_NORMAL, 0x00FF1100L, 2 + file_x, 0, FILE_W, 8);
   menu_item(M_OPEN, M_RECENT, s_open, FILE_W, 0, "Open...", "^O");
   menu_item(M_RECENT, M_FILESEP1, s_recent, FILE_W, 1, "Open recent", "");
   menu_separator(M_FILESEP1, M_TAPE, s_filesep, FILE_W, 2);
   menu_item(M_TAPE, M_FILESEP2, s_tape, FILE_W, 3, "Tape play/stop", "^F3");
   menu_separator(M_FILESEP2, M_RESET, s_filesep, FILE_W, 4);
   menu_item(M_RESET, M_FILESEP3, s_reset, FILE_W, 5, "Reset...", "F5");
   menu_separator(M_FILESEP3, M_QUIT, s_filesep, FILE_W, 6);
   menu_item(M_QUIT, M_FILEBOX, s_quit, FILE_W, 7, "Quit", "^Q");

   menu_obj(M_OPTBOX, M_MACHBOX, M_FULLSCREEN, M_SKIPAUTO, G_BOX, OS_NORMAL, 0x00FF1100L, 2 + opt_x, 0, OPT_W, 14);
   menu_item(M_FULLSCREEN, M_OPTSEP1, s_fullscreen, OPT_W, 0, "Full screen", "\007Return");
   menu_separator(M_OPTSEP1, M_FPS, s_optsep, OPT_W, 1);
   menu_item(M_FPS, M_SPEED, s_fps, OPT_W, 2, "Show speed", "F10");
   menu_item(M_SPEED, M_JOY, s_speed, OPT_W, 3, "Limit speed", "F9");
   menu_item(M_JOY, M_KBD, s_joy, OPT_W, 4, "Joystick keys", "^F8");
   menu_item(M_KBD, M_MSEP, s_kbd, OPT_W, 5, "Keyboard", "F3");
   menu_separator(M_MSEP, M_MACHINE, s_optsep, OPT_W, 6);
   menu_item(M_MACHINE, M_OPTSEP2, s_machine, OPT_W, 7, "Machine", "");
   menu_separator(M_OPTSEP2, M_SKIP0, s_optsep, OPT_W, 8);
   menu_item(M_SKIP0, M_SKIP1, s_skip[0], OPT_W, 9, "No frameskip", "F2");
   menu_item(M_SKIP1, M_SKIP2, s_skip[1], OPT_W, 10, "Skip 1 frame", "");
   menu_item(M_SKIP2, M_SKIP3, s_skip[2], OPT_W, 11, "Skip 2 frames", "");
   menu_item(M_SKIP3, M_SKIPAUTO, s_skip[3], OPT_W, 12, "Skip 3 frames", "");
   menu_item(M_SKIPAUTO, M_OPTBOX, s_skip[4], OPT_W, 13, "Auto frameskip", "");

   // the submenu lies in the same tree; the AES places it
   menu_obj(M_MACHBOX, M_SCREEN, M_464, M_6128, G_BOX, OS_NORMAL, 0x00FF1100L, 2 + opt_x, 0, MACH_W, 3);
   menu_item(M_464, M_664, s_model[0], MACH_W, 0, "CPC 464", "");
   menu_item(M_664, M_6128, s_model[1], MACH_W, 1, "CPC 664", "");
   menu_item(M_6128, M_MACHBOX, s_model[2], MACH_W, 2, "CPC 6128", "");
   menu[M_6128].ob_flags |= OF_LASTOB;

   for (i = 0; i < M_COUNT; i++) {
      rsrc_obfix(menu, i);
   }
   // the bar spans the whole screen
   wind_get(0, WF_CURRXYWH, &x, &y, &w, &h);
   menu[M_ROOT].ob_width = menu[M_BAR].ob_width = menu[M_SCREEN].ob_width = x + w;
}

// hang the Machine submenu on its entry (AES 3.3 and later)
static void menu_attach_machine (void)
{
   MENU sub;

   memset(&sub, 0, sizeof(sub));
   sub.mn_tree = menu;
   sub.mn_menu = M_MACHBOX;
   sub.mn_item = M_464;
   menu_submenu = (_AESversion >= 0x330) && menu_attach(ME_ATTACH, menu, M_MACHINE, &sub);
}

static void menu_reinstall (void)
{
   if (menu_shown) {
      menu_bar(menu, MENU_INSTALL);
   }
}

static void menu_hide (void)
{
   if (menu_shown) {
      menu_bar(menu, MENU_REMOVE);
      menu_shown = false;
   }
}

static short recent_msg[8];   // a choice from the list, still to be acted on
static bool recent_pending;

static void atari_recent_file (char *path)
{
   snprintf(path, _MAX_PATH + 1, "%s/CAP32.INF", chAppPath);
}

static void atari_recent_load (void)
{
   char path[_MAX_PATH + 1], line[_MAX_PATH + 80];
   FILE *f;

   recent_init(8);
   atari_recent_file(path);
   if ((f = fopen(path, "r")) != NULL) {
      while (fgets(line, sizeof(line), f)) {
         line[strcspn(line, "\r\n")] = 0;
         recent_parse(line, "REC");
      }
      fclose(f);
   }
}

static void atari_recent_save (void)
{
   char path[_MAX_PATH + 1];
   FILE *f;

   atari_recent_file(path);
   if ((f = fopen(path, "w")) != NULL) {
      recent_write(f, "REC");
      fclose(f);
   }
}

static void atari_recent_open (void)
{
   const char *pick = recent_pick(recent_msg); // NULL also after "Clear List"

   if (pick) {
      char path[_MAX_PATH + 1];
      strncpy(path, pick, _MAX_PATH);
      path[_MAX_PATH] = 0;
      if (!atari_insert(path)) {
         recent_remove(path); // gone or damaged
      }
   }
   atari_recent_save();
   ikbd_resync();
   atari_release_all();
}

// called by SDL's GEM driver for every AES message, from inside its event
// pump: a menu choice is only noted here and carried out in atari_poll
static int drop_message (const short *msg);

static int gem_message (const short *message)
{
   if (message[0] != MN_SELECTED) {
      return drop_message(message);
   } else if (recent_mine(message)) {
      memcpy(recent_msg, message, sizeof(recent_msg));
      recent_pending = true;
      menu_tnormal(menu, message[3], 1);
      return 1;
   } else {
      menu_pick = message[4];
      menu_tnormal(menu, message[3], 1);
      return 1;
   }
   return 0;
}

// keep the check marks in step with the settings, which keys change too
static void menu_update_checks (void)
{
   static int fps = -1, speed = -1, joy = -1, skip = -1, kbd = -1, model = -1;

   if (!menu_shown) {
      return;
   }
   if (fps != (int)CPC.scr_fps) {
      fps = CPC.scr_fps;
      menu_icheck(menu, M_FPS, fps ? 1 : 0);
   }
   if (speed != (int)CPC.limit_speed) {
      speed = CPC.limit_speed;
      menu_icheck(menu, M_SPEED, speed ? 1 : 0);
   }
   if (joy != (int)CPC.joysticks) {
      joy = CPC.joysticks;
      menu_icheck(menu, M_JOY, joy ? 1 : 0);
   }
   if (kbd != (int)vk_open) {
      kbd = vk_open;
      menu_icheck(menu, M_KBD, kbd);
   }
   if (model != (int)CPC.model) { // a snapshot can change it too
      model = CPC.model;
      for (int n = 0; n < 3; n++) {
         menu_icheck(menu, M_464 + n, n == model ? 1 : 0);
      }
   }
   if (skip != atari_frameskip) {
      skip = atari_frameskip;
      for (int n = 0; n <= FRAMESKIP_AUTO; n++) {
         menu_icheck(menu, M_SKIP0 + n, n == skip ? 1 : 0);
      }
   }
}

// switch to another CPC: its ROM, then a reset
static void atari_set_model (int model)
{
   int old = CPC.model;

   if (model == old) {
      return;
   }
   CPC.model = model;
   if (emulator_patch_ROM()) { // the ROM file is missing, nothing was loaded
      CPC.model = old;
      atari_osd("ROM file missing");
      return;
   }
   if ((model == 2) && (CPC.ram_size < 128)) { // the 6128 has 128 KB
      delete [] pbRAM;
      CPC.ram_size = 128;
      pbRAM = new byte [128 * 1024];
      ga_init_banking();
   }
   emulator_command(CAP32_RESET);
   atari_release_all();
   atari_osd(model == 0 ? "CPC 464" : model == 1 ? "CPC 664" : "CPC 6128");
}

static void atari_about (void)
{
   wait_keys_released();
   form_alert(1, "[1][Caprice32 4.2.0|Amstrad CPC emulator|"
      "(c) 1997-2005 Ulrich Doewich|Atari port " ATARI_VERSION "][  OK  ]");
   ikbd_resync();
   atari_release_all();
}

static void menu_do (int item)
{
   switch (item) {
      case M_ABOUT:
         atari_about();
         break;
      case M_OPEN:
         emulator_command(CAP32_LOADDRVA);
         break;
      case M_TAPE:
         emulator_command(CAP32_TAPEPLAY);
         break;
      case M_RESET:
         wait_keys_released();
         if (form_alert(1, "[2][Reset the CPC?|The program in memory|is lost.][Cancel|Reset]") == 2) {
            emulator_command(CAP32_RESET);
         }
         ikbd_resync();
         atari_release_all();
         break;
      case M_QUIT:
         emulator_command(CAP32_EXIT);
         break;
      case M_FULLSCREEN:
         emulator_command(CAP32_FULLSCRN);
         break;
      case M_FPS:
         emulator_command(CAP32_FPS);
         break;
      case M_SPEED:
         emulator_command(CAP32_SPEED);
         break;
      case M_JOY:
         emulator_command(CAP32_JOY);
         break;
      case M_KBD:
         emulator_command(CAP32_KEYBOARD);
         break;
      case M_464: case M_664: case M_6128:
         atari_set_model(item - M_464);
         break;
      case M_MACHINE: // only reached when there is no submenu
         if (!menu_submenu) {
            wait_keys_released();
            int n = form_alert(0, "[2][Switch the machine?|This resets the CPC.][464|664|6128]");
            ikbd_resync();
            atari_release_all();
            atari_set_model(n - 1);
         }
         break;
      case M_SKIP0: case M_SKIP1: case M_SKIP2: case M_SKIP3: case M_SKIPAUTO:
         atari_set_frameskip(item - M_SKIP0);
         break;
   }
}

#include "atari_drop.c"

/* --- called from the emulator ------------------------------------------ */

// before the program ends: the desktop would take the Q of ^Q as its own
static void atari_before_exit (void)
{
   if (atari_gem_driver()) {
      wait_keys_released();
      flush_keys();
   }
}

// once per pass of the main loop, before SDL's events are read
static void atari_poll (void)
{
   static int state = -1; // -1 = first call, 0 = XBIOS driver, 1 = GEM driver
   int item;

   if (state < 0) {
      state = atari_gem_driver();
      if (state) {
         // in the application list, and AP_TERM understood (SDL quits on it)
         if (_AESnumapps != 1) {
            menu_register(gl_apid, "  Caprice32");
         }
         if (_AESversion >= 0x400) {
            shel_write(SWM_NEWMSG, NM_APTERM, 0, NULL, NULL);
         }
         atari_recent_load();
         if (SDL_AtariGem_SetMessageHook) {
            menu_build();
            if (menu_bar(menu, MENU_INSTALL) > 0) {
               menu_shown = true;
               menu_attach_machine();
               recent_attach(menu, M_RECENT);
               atexit(menu_hide);
            }
            SDL_AtariGem_SetMessageHook(gem_message);
            av_init();
         }
         if (ikbd_install()) {
            SDL_SetEventFilter(drop_sdl_keys);
         }
      }
   }
   atari_drop_poll(state);
   if ((item = st_pick) >= 0) {
      st_pick = -1;
      atari_open_icon(item);
   }
   if (!state) {
      return;
   }
   if (hook_active) {
      ikbd_pump();
   }
   menu_update_checks();
   if ((item = menu_pick) != 0) {
      menu_pick = 0;
      menu_do(item);
   }
   if (recent_pending) {
      recent_pending = false;
      atari_recent_open();
   }
}

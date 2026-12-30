/* Caprice32 - Atari port: drag & drop and auto start (included by atari.c)

   A file can reach the emulator
   - dragged onto its window (drag & drop protocol, or VA_DRAGACCWIND from
     an AV desktop),
   - sent by the desktop or a shell (VA_START),
   - on the command line (dragged onto the program icon).
   The CPC is then reset, the file inserted, and the command that starts it
   typed: RUN"name for a disk (or |CPM), |TAPE and RUN" for a tape. A
   snapshot just runs.

   The message handling follows the GEM front ends of the Level 9 and Hugo
   ports.
*/

// cflib.h is a C header: it has parameters called "new"
#define new new_value
extern "C" {
#include <cflib.h>
}
#undef new

#define AV_PROTOKOLL      0x4700
#define VA_START          0x4711
#define AV_ACCWINDOPEN    0x4724
#define VA_DRAGACCWIND    0x4725
#define AV_ACCWINDCLOSED  0x4726
#define AV_EXIT           0x4736
#define AV_STARTED        0x4738

#ifdef __mcoldfire__
#define AV_NAME "CAP32V4E"
#else
#define AV_NAME "CAP32   "
#endif

#define BOOT_FRAMES 150   // until the CPC shows its prompt
#define KEY_FRAMES  3     // a typed key is down, then up, this long

static char drop_file[_MAX_PATH + 1];  // waiting to be opened, or empty

/* --- auto start: type a command into the CPC --------------------------- */

static char auto_text[64];
static int auto_pos;      // next character
static int auto_wait;     // pictures until the next step
static dword auto_key = NO_KEY;  // key down now

static void atari_auto_cancel (void)
{
   if (auto_key != NO_KEY) {
      atari_matrix((byte)auto_key, false);
      auto_key = NO_KEY;
      atari_restore_modifiers();
   }
   auto_text[0] = 0;
   auto_pos = 0;
}

// once per emulated picture
static void atari_auto_frame (void)
{
   if (!auto_text[auto_pos] && (auto_key == NO_KEY)) {
      return;
   }
   if (auto_wait > 0) {
      auto_wait--;
      return;
   }
   auto_wait = KEY_FRAMES;
   if (auto_key != NO_KEY) { // let the key go
      atari_matrix((byte)auto_key, false);
      auto_key = NO_KEY;
      atari_restore_modifiers();
      return;
   }
   char c = auto_text[auto_pos++];
   if (c == '\n') {
      auto_key = atari_cpc_code(CPC_RETURN);
   } else if (c == '\t') { // wait: the tape asks for a key only after a moment
      auto_wait = 50;
      return;
   } else {
      auto_key = atari_cpc_code(atari_char_to_cpc(c));
   }
   if ((byte)auto_key != NO_KEY) {
      atari_matrix((byte)auto_key, true);
      atari_matrix(0x25, (auto_key & MOD_CPC_SHIFT) != 0);
   } else {
      auto_key = NO_KEY;
   }
}

static void atari_auto_type (const char *text)
{
   atari_auto_cancel();
   strncpy(auto_text, text, sizeof(auto_text) - 1);
   auto_wait = BOOT_FRAMES;
}

// a sector of track t by its ID, or NULL
static const byte *disk_sector (int t, int id)
{
   const t_track *track = &driveA.track[t][0];

   for (dword n = 0; n < track->sectors; n++) {
      if ((track->sector[n].CHRN[2] == id) && (track->sector[n].size >= 512)) {
         return track->sector[n].data;
      }
   }
   return NULL;
}

/* The command that starts the disk in drive A: the first program in the
   directory that is not hidden, BASIC before a name without extension
   before binary. A CP/M system disk without one gets |CPM, anything else
   a catalogue. */
static void disk_command (char *cmd)
{
   int id = 0x100, track, first;
   char best[16] = "";
   int best_rank = 0;

   for (dword n = 0; n < driveA.track[0][0].sectors; n++) {
      if (driveA.track[0][0].sector[n].CHRN[2] < id) {
         id = driveA.track[0][0].sector[n].CHRN[2];
      }
   }
   // where the directory is: system (41h), data (C1h) or IBM (01h) format
   if ((id & 0xc0) == 0x40) {
      track = 2; first = 0x41;
   } else if ((id & 0xc0) == 0xc0) {
      track = 0; first = 0xc1;
   } else {
      track = 1; first = 0x01;
   }
   for (int s = 0; s < 4; s++) {
      const byte *sec = disk_sector(track, first + s);
      if (!sec) {
         continue;
      }
      for (const byte *e = sec; e < sec + 512; e += 32) {
         // user 0-15, first extent, not hidden
         if ((e[0] > 15) || (e[12] != 0) || (e[10] & 0x80)) {
            continue;
         }
         char name[16], ext[4];
         int len = 0, xlen = 0, rank = 0;
         bool typeable = true;
         for (int i = 1; i <= 8; i++) {
            char c = tolower(e[i] & 0x7f);
            if (c == ' ') {
               break;
            }
            if (atari_char_to_cpc(c) < 0) {
               typeable = false;
               break;
            }
            name[len++] = c;
         }
         for (int i = 9; i <= 11; i++) {
            char c = tolower(e[i] & 0x7f);
            if (c != ' ') {
               ext[xlen++] = c;
            }
         }
         ext[xlen] = 0;
         if (!strcmp(ext, "bas")) {
            rank = 3;
         } else if (!xlen) {
            rank = 2;
         } else if (!strcmp(ext, "bin")) {
            rank = 1;
         }
         if (typeable && len && (rank > best_rank)) {
            best_rank = rank;
            name[len] = 0;
            sprintf(best, "%s.%s", name, ext); // "name." has no extension
         }
      }
   }
   if (best_rank) {
      sprintf(cmd, "run\"%s\n", best);
   } else if (track == 2) {
      strcpy(cmd, "|cpm\n");
   } else {
      strcpy(cmd, "cat\n");
   }
}

/* --- Document History protocol ------------------------------------------ */

/* Every file opened goes to the DHST server (Start Me Up and others), whose
   AES id is in the cookie DHST. It reads the strings from our memory. The
   server opens a document again by sending VA_START. */

#define DHST_ADD 0xDADD

typedef struct {
   char *appname, *apppath, *docname, *docpath;
} t_dhst;

static t_dhst *dhst;

// memory other programs may read (global under MiNT and MagiC)
static void *global_alloc (long size)
{
   long v;
   void *p;

   if ((Getcookie(0x4D616758L, &v) == C_FOUND) ||  // MagX
       (Getcookie(0x4D694E54L, &v) == C_FOUND)) {  // MiNT
      p = (void *)Mxalloc(size, 0x20);
   } else {
      p = (void *)Malloc(size);
   }
   return ((long)p > 0) ? p : NULL;
}

// p with the drive and folder in front, DOS style
static void absolute_path (const char *p, char *out, int size)
{
   int n = 0;

   if (!p[0] || (p[1] != ':')) {
      int drv = Dgetdrv();
      char dir[_MAX_PATH + 1] = "";

      if ((p[0] != '\\') && (p[0] != '/')) {
         Dgetpath(dir, drv + 1);
         if (!dir[0] || (dir[strlen(dir) - 1] != '\\')) {
            strcat(dir, "\\");
         }
      }
      n = snprintf(out, size, "%c:%s", 'A' + drv, dir);
   }
   snprintf(out + n, size - n, "%s", p);
   for (char *s = out; *s; s++) {
      if (*s == '/') {
         *s = '\\';
      }
   }
}

static void dhst_add (const char *file)
{
   long server;
   short msg[8];
   char path[_MAX_PATH + 1];
   const char *name;

   if (!atari_aes_available() || (Getcookie(0x44485354L, &server) != C_FOUND)
         || (server <= 0) || (server == gl_apid)) { // 'DHST'
      return;
   }
   if (!dhst) {
      char cmd[_MAX_PATH + 1] = "", tail[128];

      dhst = (t_dhst *)global_alloc(sizeof(t_dhst) + 16 + 3 * (_MAX_PATH + 1));
      if (!dhst) {
         return;
      }
      dhst->appname = (char *)(dhst + 1);
      dhst->apppath = dhst->appname + 16;
      dhst->docpath = dhst->apppath + _MAX_PATH + 1;
      dhst->docname = dhst->docpath + _MAX_PATH + 1;
      strcpy(dhst->appname, "Caprice32");
      // the program: from shel_read, else its name in the current folder
      if (!shel_read(cmd, tail) || !strchr(cmd, '\\') || (strlen(cmd) < 4)) {
#ifdef __mcoldfire__
         strcpy(cmd, "CAP32V4E.PRG");
#else
         strcpy(cmd, "CAP32.PRG");
#endif
      }
      absolute_path(cmd, dhst->apppath, _MAX_PATH + 1);
   }
   absolute_path(file, path, sizeof(path));
   strcpy(dhst->docpath, path);
   name = strrchr(path, '\\');
   strcpy(dhst->docname, name ? name + 1 : path);
   memset(msg, 0, sizeof(msg));
   msg[0] = (short)DHST_ADD;
   msg[1] = gl_apid;
   *(t_dhst **)(msg + 3) = dhst;
   appl_write((short)server, 16, msg);
}

// a file was opened: into File / Open recent, and tell the DHST server
static void atari_remember (const char *file)
{
   if (atari_gem_driver()) {
      char path[_MAX_PATH + 1];
      absolute_path(file, path, sizeof(path));
      recent_add(path);
      atari_recent_save();
   }
   dhst_add(file);
}

/* --- opening ------------------------------------------------------------ */

// insert a file and start it
static void atari_start_file (char *name)
{
   char cmd[64];
   const char *what;

   atari_auto_cancel();
   emulator_command(CAP32_RESET);
   atari_release_all();
   what = media_load(name);
   if (!what) {
      atari_osd("Cannot load this file");
      return;
   }
   atari_remember(name);
   if (!strcmp(what, "Disk A")) {
      disk_command(cmd);
      atari_auto_type(cmd);
   } else if (!strcmp(what, "Tape")) {
      // RUN" says "Press PLAY then any key"
      atari_auto_type("|tape\nrun\"\n\t ");
   }
   atari_osd(what);
}

// the first file name of a command line: in quotes ('...', '' is a quote)
// if it has blanks
static void first_name (const char *cmd, char *out, int max)
{
   int n = 0;

   while (*cmd == ' ') {
      cmd++;
   }
   if (*cmd == '\'') {
      cmd++;
      while (*cmd && (n < max - 1)) {
         if (*cmd == '\'') {
            if (cmd[1] != '\'') {
               break;
            }
            cmd++;
         }
         out[n++] = *cmd++;
      }
   } else {
      while (*cmd && (*cmd != ' ') && (n < max - 1)) {
         out[n++] = *cmd++;
      }
   }
   out[n] = 0;
}

// the program was started with a file, e.g. dropped onto its icon
static void atari_open_args (int argc, char **argv)
{
   static char line[2 * _MAX_PATH];
   FILE *f;

   if (argc < 2) {
      return;
   }
   line[0] = 0;
   for (int i = 1; i < argc; i++) { // a name with blanks may come in pieces
      if (strlen(line) + strlen(argv[i]) + 2 >= sizeof(line)) {
         break;
      }
      if (i > 1) {
         strcat(line, " ");
      }
      strcat(line, argv[i]);
   }
   if ((f = fopen(line, "rb")) != NULL) {
      fclose(f);
      strncpy(drop_file, line, _MAX_PATH);
   } else {
      first_name(line, drop_file, sizeof(drop_file));
   }
}

/* --- GEM messages ------------------------------------------------------- */

static short av_server = -1;
static short av_win = -1;      // the window announced to the AV server
static char *av_name;          // in global memory

static void av_send (int type, int w3, const void *ptr)
{
   short msg[8];
   unsigned long a = (unsigned long)ptr;

   if (av_server < 0) {
      return;
   }
   msg[0] = type;
   msg[1] = gl_apid;
   msg[2] = 0;
   msg[3] = w3;
   msg[4] = msg[5] = 0;
   msg[6] = (short)(a >> 16);
   msg[7] = (short)a;
   appl_write(av_server, 16, msg);
}

static void av_exit (void)
{
   if (av_server >= 0) {
      if (av_win >= 0) {
         av_send(AV_ACCWINDCLOSED, av_win, NULL);
      }
      av_send(AV_EXIT, gl_apid, NULL);
      av_server = -1;
   }
}

// the AV server: AVSERVER in the environment, then the known names
static void av_init (void)
{
   static const char *const names[] = {
      "AVSERVER", "GEMINI  ", "THING   ", "JINNEE  ", "MAGXDESK"
   };
   char *env = NULL, name[9];
   int i;

   if (shel_envrn(&env, "AVSERVER=") && env && *env) {
      for (i = 0; (i < 8) && env[i] && (env[i] != '.'); i++) {
         name[i] = toupper(env[i]);
      }
      while (i < 8) {
         name[i++] = ' ';
      }
      name[8] = 0;
      av_server = appl_find(name);
   }
   for (i = 0; (av_server < 0) && (i < (int)(sizeof(names) / sizeof(names[0]))); i++) {
      av_server = appl_find((char *)names[i]);
   }
   if (av_server == gl_apid) {
      av_server = -1;
   }
   if (av_server < 0) {
      return;
   }
   // readable by the server: global memory under MiNT
   av_name = (char *)Mxalloc(10, 0x20);
   if ((long)av_name <= 0) {
      av_server = -1;
      return;
   }
   strcpy(av_name, AV_NAME);
   // VA_START, AV_STARTED and quoted names are understood
   av_send(AV_PROTOKOLL, 0x0002 | 0x0004 | 0x0010, av_name);
   atexit(av_exit);
}

// full screen and back make a new window: keep the AV server up to date
static void av_window (void)
{
   static dword next;
   short w, owner, d;

   if ((av_server < 0) || ((int)(SDL_GetTicks() - next) < 0)) {
      return;
   }
   next = SDL_GetTicks() + 1000;
   for (w = 1; w < 64; w++) {
      owner = -1;
      if (wind_get(w, WF_OWNER, &owner, &d, &d, &d) && (owner == gl_apid)) {
         break;
      }
   }
   if (w == 64) {
      w = -1;
   }
   if (w != av_win) {
      if (av_win >= 0) {
         av_send(AV_ACCWINDCLOSED, av_win, NULL);
      }
      av_win = w;
      if (av_win >= 0) {
         av_send(AV_ACCWINDOPEN, av_win, NULL);
      }
   }
}

static const char *msg_string (const short *w)
{
   return (const char *)(((unsigned long)(unsigned short)w[0] << 16) | (unsigned short)w[1]);
}

// drag & drop: the sender names a pipe, we ask for the file names (ARGS)
static void drag_drop (const short *msg)
{
   static char exts[DD_EXTSIZE] = "ARGS";
   char name[DD_NAMEMAX], ext[5], *args;
   long size;
   int fd;

   fd = dd_open(msg[7], exts);
   if (fd < 0) {
      return;
   }
   for (;;) {
      if (!dd_rtry(fd, name, ext, &size)) {
         break;
      }
      if (!strncmp(ext, "ARGS", 4) && (size > 0) && (size < 4096)) {
         if (!dd_reply(fd, DD_OK)) {
            return; // dd_reply closed the pipe
         }
         args = (char *)malloc(size + 1);
         if (args && (Fread(fd, size, args) == size)) {
            args[size] = 0;
            first_name(args, drop_file, sizeof(drop_file));
         }
         free(args);
         break;
      }
      if (!dd_reply(fd, DD_EXT)) {
         return;
      }
   }
   dd_close(fd);
}

// called from SDL's event pump: only the file name is noted here
static int drop_message (const short *msg)
{
   const char *s;

   switch (msg[0]) {
      case AP_DRAGDROP:
         drag_drop(msg);
         return 1;
      case VA_DRAGACCWIND:
         if ((s = msg_string(&msg[6])) != NULL) {
            first_name(s, drop_file, sizeof(drop_file));
         }
         return 1;
      case VA_START: {
         short reply[8] = { (short)AV_STARTED, gl_apid, 0, msg[3], msg[4], 0, 0, 0 };
         if ((s = msg_string(&msg[3])) != NULL) {
            first_name(s, drop_file, sizeof(drop_file));
         }
         appl_write(msg[1], 16, reply);
         return 1;
      }
   }
   return 0;
}

// from the main loop: open what has arrived
static void atari_drop_poll (bool gem)
{
   if (gem) {
      av_window();
   }
   if (drop_file[0]) {
      char name[_MAX_PATH + 1];
      strcpy(name, drop_file);
      drop_file[0] = 0;
      if (gem && (av_win >= 0)) {
         wind_set(av_win, WF_TOP, 0, 0, 0, 0);
      }
      atari_start_file(name);
   }
}

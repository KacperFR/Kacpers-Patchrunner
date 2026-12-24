#include <errno.h>
#include <pthread.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/syscall.h>
#include <unistd.h>

#ifdef __SCE__
#include <ps5/kernel.h>
#endif

#include "cr_api.h"
#include "cr_config.h"
#include "cr_log.h"
#include "cr_notifications.h"
#include "cr_paths.h"
#include "cr_tile_pkg.h"
#include "jb.h"

/* ----------------------------------------------------------------------- */
/* sceAppInstUtil ABI structs and prototypes. */

extern int sceAppInstUtilInitialize(void);
extern int sceAppInstUtilAppInstallAll(void *);

#ifdef CHEATRUNNER_HAVE_TILE_PKG
#define HB_CONTENTID_SIZE        0x30
#define HB_PLAYGOSCENARIOID_SIZE 3
#define HB_LANGUAGE_SIZE         8
#define HB_NUM_LANGUAGES         30
#define HB_NUM_IDS               64

typedef char hb_content_id_t[HB_CONTENTID_SIZE];
typedef char hb_playgo_scenario_id_t[HB_PLAYGOSCENARIOID_SIZE];
typedef char hb_language_t[HB_LANGUAGE_SIZE];

typedef struct {
  hb_content_id_t content_id;
  int             content_type;
  int             content_platform;
} hb_pkg_info_t;

typedef struct {
  const char *uri;
  const char *ex_uri;
  const char *playgo_scenario_id;
  const char *content_id;
  const char *content_name;
  const char *icon_url;
} hb_meta_info_t;

typedef struct {
  hb_language_t            languages[HB_NUM_LANGUAGES];
  hb_playgo_scenario_id_t  playgo_scenario_ids[HB_NUM_IDS];
  hb_content_id_t          content_ids[HB_NUM_IDS];
  long                     unknown[810];
} hb_playgo_info_t;

extern int sceAppInstUtilInstallByPackage(hb_meta_info_t   *meta,
                                          hb_pkg_info_t    *pkg_info,
                                          hb_playgo_info_t *play);
extern int sceAppInstUtilAppInstallPkg(const char        *path,
                                       hb_pkg_info_t     *pkg_info);

/* Embedded PKG data (generated at build time from dist/CheatRunner.pkg) */
#include "cheatrunner_tile_pkg.h"  /* g_cheatrunner_tile_pkg[], _len */
#endif

/* ----------------------------------------------------------------------- */

#define TILE_PKG_PATH   CHEATRUNNER_DATA_DIR "/cheatrunner-tile.pkg"
#define TILE_TITLE_ID   "CHTR09999"
#define TILE_APPMETA    "/user/appmeta/" TILE_TITLE_ID

/* Native PS5 Media tab WebApp tile (applicationCategoryType 65536). */
#define MEDIATILE_TITLE_ID   "KPRN00001"
#define MEDIATILE_TITLE_NAME "Kacpers Patchrunner"

static int
appinst_init_once(void) {
  /* Initialize once: repeated calls reset the IPMI state. */
  static pthread_mutex_t ai_mtx  = PTHREAD_MUTEX_INITIALIZER;
  static int             ai_done = 0;
  static int             ai_rc   = 0;
  pthread_mutex_lock(&ai_mtx);
  if (!ai_done) {
    ai_rc   = sceAppInstUtilInitialize();
    ai_done = 1;
  }
  pthread_mutex_unlock(&ai_mtx);
  return ai_rc;
}

#ifdef CHEATRUNNER_HAVE_TILE_PKG
static int
install_pkg_at_path(const char *path) {
  (void)appinst_init_once();

  /* /data/... -> /user/data/... so the install service sandbox can see it. */
  char sdk_path[1024];
  if (strncmp(path, "/data/", 6) == 0)
    snprintf(sdk_path, sizeof(sdk_path), "/user%s", path);
  else
    snprintf(sdk_path, sizeof(sdk_path), "%s", path);

  /* Primary: direct install. */
  hb_pkg_info_t pkg = {0};
  int rc = sceAppInstUtilAppInstallPkg(sdk_path, &pkg);
  if (rc == 0) return 0;

  cr_log("warn", "tile_pkg",
         "sceAppInstUtilAppInstallPkg rc=0x%08x — trying InstallByPackage",
         (unsigned)rc);

  /* Fallback: InstallByPackage with a file:// URI. */
  char file_uri[1024];
  snprintf(file_uri, sizeof(file_uri), "file://%s", sdk_path);

  hb_meta_info_t   meta   = {0};
  hb_pkg_info_t    pkg2   = {0};
  hb_playgo_info_t playgo = {0};
  meta.uri                = file_uri;
  meta.ex_uri             = "";
  meta.playgo_scenario_id = "";
  meta.content_id         = "";
  meta.content_name       = "CheatRunner";
  meta.icon_url           = "";

  int rc2 = sceAppInstUtilInstallByPackage(&meta, &pkg2, &playgo);
  return (rc2 == 0) ? 0 : rc;
}
#else
static int
write_raw_file(const char *path, const void *buf, size_t len) {
  FILE *f = fopen(path, "wb");
  if (!f) return -1;
  size_t n = fwrite(buf, 1, len, f);
  fclose(f);
  return (n == len) ? 0 : -1;
}

static int
install_media_webapp_tile(uint16_t web_port) {
#ifndef __SCE__
  (void)web_port;
  (void)write_raw_file;
  (void)appinst_init_once;
  return 0;
#else
  char base_dir[128], sys_dir[128], param_path[160], icon_path[160];
  snprintf(base_dir,   sizeof(base_dir),   "/user/app/%s", MEDIATILE_TITLE_ID);
  snprintf(sys_dir,    sizeof(sys_dir),    "/user/app/%s/sce_sys", MEDIATILE_TITLE_ID);
  snprintf(param_path, sizeof(param_path), "%s/param.json", sys_dir);
  snprintf(icon_path,  sizeof(icon_path),  "%s/icon0.png", sys_dir);

  char param[512];
  int plen = snprintf(param, sizeof(param),
      "{\n"
      "  \"applicationCategoryType\": 65536,\n"
      "  \"titleId\": \"%s\",\n"
      "  \"deeplinkUri\": \"http://127.0.0.1:%u/\",\n"
      "  \"localizedParameters\": {\n"
      "    \"defaultLanguage\": \"en-US\",\n"
      "    \"en-US\": {\n"
      "      \"titleName\": \"%s\"\n"
      "    }\n"
      "  }\n"
      "}\n",
      MEDIATILE_TITLE_ID, (unsigned)web_port, MEDIATILE_TITLE_NAME);

  size_t icon_len = 0;
  const unsigned char *icon_png = cr_get_icon_png(&icon_len);
  if (plen <= 0 || !icon_png || icon_len == 0) {
    cr_log("warn", "tile_pkg", "mediatile: invalid param or icon asset");
    return -1;
  }

  /* Skip slow (~6s) AppInstUtil re-registration if tile assets already match on disk. */
  {
    FILE *ef = fopen(param_path, "rb");
    if (ef) {
      char cur[512];
      size_t rn = fread(cur, 1, sizeof(cur), ef);
      fclose(ef);
      struct stat st_ic;
      if (rn == (size_t)plen && memcmp(cur, param, rn) == 0 &&
          stat(icon_path, &st_ic) == 0 && (size_t)st_ic.st_size == icon_len) {
        cr_log("info", "tile_pkg",
               "mediatile: %s already registered in Media tab (port %u) — skipping",
               MEDIATILE_TITLE_ID, (unsigned)web_port);
        return 0;
      }
    }
  }

  int init_rc = appinst_init_once();
  if (init_rc != 0) {
    cr_log("warn", "tile_pkg", "mediatile: sceAppInstUtilInitialize -> 0x%08x", (unsigned)init_rc);
    return -1;
  }

  mkdir("/user/app", 0700);
  mkdir(base_dir, 0755);
  mkdir(sys_dir, 0755);

  if (write_raw_file(param_path, param, (size_t)plen) != 0 ||
      write_raw_file(icon_path, icon_png, icon_len) != 0) {
    cr_log("warn", "tile_pkg", "mediatile: failed to write %s assets (errno=%d)",
           MEDIATILE_TITLE_ID, errno);
    return -1;
  }

  typedef int (*install_dir_fn_t)(const char *, const char *, void *);
  install_dir_fn_t fn_inst = NULL;
  uint32_t handle = 0;
  if (kernel_dynlib_handle(-1, "libSceAppInstUtil.sprx", &handle) == 0) {
    fn_inst = (install_dir_fn_t)kernel_dynlib_resolve(-1, handle, "Wudg3Xe3heE");
  }

  int rc;
  if (fn_inst) {
    rc = fn_inst(MEDIATILE_TITLE_ID, "/user/app/", NULL);
  } else {
    rc = sceAppInstUtilAppInstallAll(NULL);
  }

  if (rc == 0) {
    cr_log("info", "tile_pkg",
           "mediatile: registered %s (%s -> http://127.0.0.1:%u/) in Media tab",
           MEDIATILE_TITLE_ID, MEDIATILE_TITLE_NAME, (unsigned)web_port);
    notify(MEDIATILE_TITLE_NAME ": Media tab shortcut installed!");
  } else {
    cr_log("warn", "tile_pkg",
           "mediatile: registration failed for %s (rc=0x%08x)",
           MEDIATILE_TITLE_ID, (unsigned)rc);
  }
  return (rc == 0) ? 0 : -1;
#endif
}
#endif

static void *
tile_autoinstall_thread(void *arg) {
  (void)arg;

  pthread_mutex_lock(&g_cfg_lock);
  int autoinstall_enabled = g_cfg.tile_autoinstall_enabled;
  int http_port = g_cfg.http_port;
  pthread_mutex_unlock(&g_cfg_lock);
  if (!autoinstall_enabled) {
    cr_log("info", "tile_pkg", "auto-install disabled in config — skipping");
    return NULL;
  }
  if (http_port <= 0 || http_port > 65535) {
    http_port = 9999;
  }

#ifndef CHEATRUNNER_HAVE_TILE_PKG
  (void)install_media_webapp_tile((uint16_t)http_port);
  return NULL;
#else
  /* Already installed: skip, since AppPrepareOverwriteByPackage on every boot crashes the SceShellCore
   * installer queue on some firmwares. */
  struct stat st;
  if (stat(TILE_APPMETA, &st) == 0) {
    cr_log("info", "tile_pkg", TILE_TITLE_ID " already installed, skipping");
    return NULL;
  }

  /* Notify immediately so the user sees feedback before the disk write. */
  notify("CheatRunner: installing PKG...");
  cr_log("info", "tile_pkg", "tile not yet installed — starting install");

  /* 3 s lets the SceShellCore installer queue settle; only a cold first boot needs the full 30 s. */
  sleep(3);

  if (jb_escalate_pid(getpid()) != 0) {
    cr_log("warn", "tile_pkg", "jb_escalate_pid failed; PKG install may fail");
  }

  /* Write the embedded PKG bytes to disk. */
  cr_log("info", "tile_pkg", "writing %s (%zu bytes)",
         TILE_PKG_PATH, g_cheatrunner_tile_pkg_len);
  if (write_file_atomic(TILE_PKG_PATH,
                        g_cheatrunner_tile_pkg,
                        g_cheatrunner_tile_pkg_len) != 0) {
    cr_log("error", "tile_pkg", "write failed — errno %d", errno);
    notify("CheatRunner: tile PKG write failed");
    return NULL;
  }

  int rc = install_pkg_at_path(TILE_PKG_PATH);
  if (rc == 0) {
    cr_log("info", "tile_pkg", "home-screen tile installed");
    notify("CheatRunner: PKG installed!");
  } else {
    cr_log("warn", "tile_pkg", "install failed rc=0x%08x", (unsigned)rc);
    notify("CheatRunner: tile install failed (0x%08x)", (unsigned)rc);
  }
  return NULL;
#endif
}

void
cr_tile_autoinstall_init(void) {
  pthread_t      t;
  pthread_attr_t a;
  pthread_attr_init(&a);
  pthread_attr_setdetachstate(&a, PTHREAD_CREATE_DETACHED);
  if (pthread_create(&t, &a, tile_autoinstall_thread, NULL) != 0)
    cr_log("warn", "tile_pkg", "could not spawn tile-install thread");
  pthread_attr_destroy(&a);
}

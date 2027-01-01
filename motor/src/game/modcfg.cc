#include "game/modcfg.h"

#include <stdio.h>

#include "game/config.h"
#include "game/gconfig.h"
#include "platform_compat.h"
#include "plib/db/db.h"
#include "plib/gnw/debug.h"
#include "plib/gnw/gnw.h"
#include "plib/gnw/svga.h"

namespace fallout {

#define MOD_SETTINGS_FILE_NAME "fallout-ptbr.ini"

// Exists only while shaders are being compiled.
#define HD_TEST_FILE_NAME "hd-teste.tmp"

ModSettings gModSettings = {
    1, // monitor
    0, // width
    0, // height
    0, // scale
    WINDOW_MODE_FULLSCREEN, // windowMode
    false, // exclusive
    true, // sharpFilter
    true, // clearText
    true, // smoothMovies
    true, // hd
    FIXED_SCREEN_MODE_FILL, // fixedScreens
    800, // ifaceBarWidth
    1, // ifaceSideArt
    false, // ifaceSidesFromEdge
    false, // absoluteMouse
    true, // autosave
    true, // highlight
    false, // skipIntro
    true, // tips
    0, // tipsSeen
    false, // log
    true, // isNew
};

#define MOD_LANGUAGE "portuguese"

static bool has_own_files = false;
static bool is_language_ready = false;

static bool file_exists(const char* path)
{
    FILE* stream = compat_fopen(path, "rb");
    if (stream == NULL) {
        return false;
    }
    fclose(stream);
    return true;
}

static bool has_mod_folder()
{
    static int is_found = -1;
    if (is_found == -1) {
        is_found = file_exists(MOD_FOLDER "\\LEIA-ME.txt") ? 1 : 0;
    }
    return is_found == 1;
}

const char* modGetPath(const char* name)
{
    static char path[COMPAT_MAX_PATH];
    snprintf(path, sizeof(path), "%s%s", has_mod_folder() ? MOD_FOLDER "\\" : "", name);
    return path;
}

void modUseFiles()
{
    if (file_exists(MOD_FOLDER "\\dados\\TEXT\\PORTUGUESE\\GAME\\MODPTBR.MSG")) {
        db_set_mod_path(MOD_FOLDER "\\dados\\");
        has_own_files = true;
    }
}

void modLogFiles()
{
    debug_printf("mod: %s, %s\n",
        is_language_ready ? MOD_LANGUAGE : "no texts",
        has_own_files ? "own folder" : "data folder of the game");
}

static void raise_volume(const char* key)
{
    int volume;
    if (config_get_value(&game_config, GAME_CONFIG_SOUND_KEY, key, &volume) && volume == 22281) {
        config_set_value(&game_config, GAME_CONFIG_SOUND_KEY, key, 26000);
    }
}

void modPrepareGame()
{
    dir_entry de;
    if (db_dir_entry("text\\" MOD_LANGUAGE "\\game\\modptbr.msg", &de) == 0) {
        gconfig_set_language(MOD_LANGUAGE);
        is_language_ready = true;
    } else {
        GNWSystemError("Os textos em portugu\xC3\xAAs n\xC3\xA3o est\xC3\xA3o aqui, ent\xC3\xA3o o jogo vai abrir em ingl\xC3\xAAs.\n\nExtraia de novo o ZIP inteiro na pasta do Fallout, com a pasta " MOD_FOLDER ".");
    }

    if (!gModSettings.isNew) {
        return;
    }

    // The first time. Voices are in English, and the volume which the game comes
    // with is low. Nobody has changed it if it is still the same.
    config_set_value(&game_config, GAME_CONFIG_PREFERENCES_KEY, GAME_CONFIG_SUBTITLES_KEY, 1);
    config_set_value(&game_config, GAME_CONFIG_PREFERENCES_KEY, GAME_CONFIG_RUNNING_KEY, 1);
    raise_volume(GAME_CONFIG_MASTER_VOLUME_KEY);
    raise_volume(GAME_CONFIG_MUSIC_VOLUME_KEY);
    raise_volume(GAME_CONFIG_SNDFX_VOLUME_KEY);
    raise_volume(GAME_CONFIG_SPEECH_VOLUME_KEY);

    gModSettings.isNew = false;
    modSettingsSave();
    gconfig_save();
}

static void readInt(Config* config, const char* section, const char* key, int min, int max, int* valuePtr)
{
    int value;
    if (config_get_value(config, section, key, &value) && value >= min && value <= max) {
        *valuePtr = value;
    }
}

static void readBool(Config* config, const char* section, const char* key, bool* valuePtr)
{
    int value = *valuePtr ? 1 : 0;
    readInt(config, section, key, 0, 1, &value);
    *valuePtr = value != 0;
}

void modSettingsLoad()
{
    // `config_load` creates file which does not exist. Older versions had it next
    // to the game.
    bool is_old_place = false;
    const char* path = modGetPath(MOD_SETTINGS_FILE_NAME);
    if (!file_exists(path)) {
        path = MOD_SETTINGS_FILE_NAME;
        if (!file_exists(path)) {
            return;
        }
        is_old_place = true;
    }

    Config config;
    if (!config_init(&config)) {
        return;
    }

    ModSettings* s = &gModSettings;
    if (config_load(&config, path, false)) {
        s->isNew = false;
        readInt(&config, "MAIN", "MONITOR", 1, 16, &(s->monitor));
        readInt(&config, "MAIN", "SCR_WIDTH", 0, 16384, &(s->width));
        readInt(&config, "MAIN", "SCR_HEIGHT", 0, 16384, &(s->height));
        readInt(&config, "MAIN", "SCALE", 0, 16, &(s->scale));
        readInt(&config, "MAIN", "WINDOWED", 0, WINDOW_MODE_COUNT - 1, &(s->windowMode));
        readBool(&config, "MAIN", "EXCLUSIVE", &(s->exclusive));
        readBool(&config, "MAIN", "SHARP_FILTER", &(s->sharpFilter));
        readBool(&config, "MAIN", "CLEAR_TEXT", &(s->clearText));
        readBool(&config, "MAIN", "SMOOTH_MOVIES", &(s->smoothMovies));
        readBool(&config, "MAIN", "HD", &(s->hd));
        readInt(&config, "MAIN", "FIXED_SCREENS", 0, FIXED_SCREEN_MODE_COUNT - 1, &(s->fixedScreens));
        readInt(&config, "IFACE", "IFACE_BAR_WIDTH", 640, 800, &(s->ifaceBarWidth));
        readInt(&config, "IFACE", "IFACE_BAR_SIDE_ART", 0, 99, &(s->ifaceSideArt));
        readBool(&config, "IFACE", "IFACE_BAR_SIDES_ORI", &(s->ifaceSidesFromEdge));
        readBool(&config, "OTHER_SETTINGS", "SYSTEM_MOUSE", &(s->absoluteMouse));
        readBool(&config, "OTHER_SETTINGS", "AUTOSAVE", &(s->autosave));
        readBool(&config, "OTHER_SETTINGS", "HIGHLIGHT", &(s->highlight));
        readBool(&config, "OTHER_SETTINGS", "SKIP_INTRO", &(s->skipIntro));
        readBool(&config, "OTHER_SETTINGS", "TIPS", &(s->tips));
        readInt(&config, "OTHER_SETTINGS", "TIPS_SEEN", 0, 0x7FFFFFFF, &(s->tipsSeen));
        readBool(&config, "OTHER_SETTINGS", "LOG", &(s->log));
    }

    config_exit(&config);

    if (is_old_place) {
        modSettingsSave();
    }
}

// Writes the whole file, so comments are always there.
bool modSettingsSave()
{
    FILE* stream = compat_fopen(modGetPath(MOD_SETTINGS_FILE_NAME), "wt");
    if (stream == NULL) {
        return false;
    }

    const ModSettings* s = &gModSettings;
    fprintf(stream,
        "; Fallout: Versao Definitiva PT-BR\n"
        "; Tudo aqui pode ser mudado dentro do jogo, em OPCOES > MOD PT-BR.\n"
        "; Se apagar este arquivo, o jogo volta para os valores padrao.\n"
        "\n"
        "[MAIN]\n"
        "; Monitor: 1 = principal, 2 = segundo...\n"
        "MONITOR=%d\n"
        "; Tamanho da imagem: 0 = resolucao atual do monitor\n"
        "SCR_WIDTH=%d\n"
        "SCR_HEIGHT=%d\n"
        "; Ampliacao: 0 = automatica, 1, 2, 3... = fixa\n"
        "SCALE=%d\n"
        "; 0 = tela cheia sem moldura, 1 = janela, 2 = janela sem moldura\n"
        "WINDOWED=%d\n"
        "; 1 = tela cheia exclusiva, troca o modo do monitor\n"
        "EXCLUSIVE=%d\n"
        "; 1 = suaviza o contorno dos pixels quando a ampliacao nao e exata\n"
        "SHARP_FILTER=%d\n"
        "; 1 = letras mais claras e com contorno\n"
        "CLEAR_TEXT=%d\n"
        "; 1 = imagem em HD, feita pela placa de video\n"
        "HD=%d\n"
        "; Sem HD: 1 = suaviza os videos, 0 = pixels originais\n"
        "SMOOTH_MOVIES=%d\n"
        "; Menu, videos, dialogos e outras telas feitas em 640x480:\n"
        "; 0 = tamanho original com bordas, 1 = tela cheia, 2 = tela cheia esticada\n"
        "FIXED_SCREENS=%d\n"
        "\n"
        "[IFACE]\n"
        "; Painel de baixo: largura (640 ou 800) e laterais (0 = sem, 1 e 2)\n"
        "IFACE_BAR_WIDTH=%d\n"
        "IFACE_BAR_SIDE_ART=%d\n"
        "IFACE_BAR_SIDES_ORI=%d\n"
        "\n"
        "[OTHER_SETTINGS]\n"
        "; 1 = usa a velocidade do ponteiro do Windows\n"
        "SYSTEM_MOUSE=%d\n"
        "; Salva sozinho no espaco 10 ao entrar em um mapa novo\n"
        "AUTOSAVE=%d\n"
        "; Shift esquerdo destaca itens e recipientes\n"
        "HIGHLIGHT=%d\n"
        "; 1 = vai direto para o menu\n"
        "SKIP_INTRO=%d\n"
        "; 1 = dicas para quem esta comecando, cada uma aparece uma vez\n"
        "TIPS=%d\n"
        "; Dicas que ja apareceram, 0 = mostra todas de novo\n"
        "TIPS_SEEN=%d\n"
        "; 1 = grava registro-ptbr.txt, para descobrir a causa de um problema\n"
        "LOG=%d\n",
        s->monitor,
        s->width,
        s->height,
        s->scale,
        s->windowMode,
        s->exclusive,
        s->sharpFilter,
        s->clearText,
        s->hd,
        s->smoothMovies,
        s->fixedScreens,
        s->ifaceBarWidth,
        s->ifaceSideArt,
        s->ifaceSidesFromEdge,
        s->absoluteMouse,
        s->autosave,
        s->highlight,
        s->skipIntro,
        s->tips,
        s->tipsSeen,
        s->log);

    bool ok = ferror(stream) == 0;
    return fclose(stream) == 0 && ok;
}

void modSettingsGetVideoOptions(VideoOptions* video_options)
{
    const ModSettings* s = &gModSettings;
    video_options->width = s->width;
    video_options->height = s->height;
    video_options->windowMode = s->windowMode;
    video_options->scale = s->scale;
    video_options->display = s->monitor - 1;
    video_options->exclusive = s->exclusive;
    video_options->sharpFilter = s->sharpFilter;
    video_options->smoothMovies = s->smoothMovies;
    video_options->hd = s->hd;
    video_options->fixedScreenMode = s->fixedScreens;
    video_options->absoluteMouse = s->absoluteMouse;
}

void modSettingsStartHd()
{
    if (!gModSettings.hd) {
        return;
    }

    // Game was closed in the middle of this last time, so the driver of the
    // video card has crashed. Do not try again.
    FILE* stream = compat_fopen(modGetPath(HD_TEST_FILE_NAME), "rb");
    if (stream != NULL) {
        fclose(stream);
        compat_remove(modGetPath(HD_TEST_FILE_NAME));
        debug_printf("hd: turned off after a crash\n");
        gModSettings.hd = false;
        modSettingsSave();
        svgaSetHd(false);
        return;
    }

    stream = compat_fopen(modGetPath(HD_TEST_FILE_NAME), "wb");
    if (stream != NULL) {
        fclose(stream);
    }
    svgaSetHd(true);
    compat_remove(modGetPath(HD_TEST_FILE_NAME));
}

} // namespace fallout

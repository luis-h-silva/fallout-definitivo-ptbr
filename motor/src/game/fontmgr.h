#ifndef FALLOUT_GAME_FONTMGR_H_
#define FALLOUT_GAME_FONTMGR_H_

namespace fallout {

int FMInit();
void FMExit();
void FMtext_font(int font);
void FMtext_set_clear(bool enabled);
bool FMtext_get_clear();
int FMtext_height();
int FMtext_width(const char* string);
int FMtext_char_width(char c);
int FMtext_mono_width(const char* string);
int FMtext_spacing();
int FMtext_size(const char* string);
int FMtext_max();
int FMtext_curr();
// PT-BR: rows of a capital letter in the current font.
void FMtext_capital_rows(int* top, int* bottom);
// PT-BR: color which is used for this one when texts are highlighted.
int FMtext_clear_color(int color);
void FMtext_to_buf(unsigned char* buf, const char* string, int length, int pitch, int color);

} // namespace fallout

#endif /* FALLOUT_GAME_FONTMGR_H_ */

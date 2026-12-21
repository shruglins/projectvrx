/* The sample data of assets/sounds/saturn inside the program (D-SND-6).
 * VRX_SOUND_DIR is set by the build files. Nothing but assembly here, so
 * the change of section cannot disturb compiled code. */

#include "audio/vrx_sound_files.h"

#define STR2(x) #x
#define STR(x) STR2(x)
#define SYMBOL STR(__USER_LABEL_PREFIX__) "vrx_sound_bank"

__asm__(".data\n"
        ".balign 4\n"
        ".globl " SYMBOL "\n" SYMBOL ":\n" VRX_SOUND_FILES
        ".text\n");

typedef int vrx_sound_data_not_empty; /* ISO C wants a declaration */

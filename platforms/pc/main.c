#include <stdio.h>

#include "core/vrx_core.h"

int main(void)
{
    printf("%s %s (PC development build)\n",
           vrx_core_name(), vrx_core_version());
    return 0;
}

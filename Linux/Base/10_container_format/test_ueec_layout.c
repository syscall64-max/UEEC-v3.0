#include "ueec.h"

#include <stdio.h>

int main(void)
{
    printf("UEEC C structure layout\n\n");

    printf("ueec_hdr          : %zu bytes\n",
           sizeof(ueec_hdr));

    printf("ueec_package_hdr  : %zu bytes\n",
           sizeof(ueec_package_hdr));

    printf("ueec_package_info : %zu bytes\n",
           sizeof(ueec_package_info));

    printf("ueec_sh16         : %zu bytes\n",
           sizeof(ueec_sh16));

    printf("ueec_sh32         : %zu bytes\n",
           sizeof(ueec_sh32));

    printf("ueec_sh64         : %zu bytes\n",
           sizeof(ueec_sh64));

    printf("\nAll static layout assertions: PASS\n");

    return 0;
}

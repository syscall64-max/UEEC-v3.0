#include "ueec.h"
#include "ueec_reloc.h"
#include "ueec_export.h"
#include "ueec_import.h"

#include <stdio.h>

#define CHECK_SIZE(type, expected) \
    _Static_assert(sizeof(type) == (expected), \
                   "Invalid size: " #type)

CHECK_SIZE(ueec_hdr, 10);
CHECK_SIZE(ueec_package_hdr, 6);

CHECK_SIZE(ueec_reloc, 4);

CHECK_SIZE(ueec_reloc_couple16, 4);
CHECK_SIZE(ueec_reloc_couple32, 6);
CHECK_SIZE(ueec_reloc_couple64, 10);

CHECK_SIZE(ueec_reloc_block16, 4);
CHECK_SIZE(ueec_reloc_block32, 8);
CHECK_SIZE(ueec_reloc_block64, 16);

CHECK_SIZE(ueec_export, 4);

CHECK_SIZE(ueec_export_groups16, 4);
CHECK_SIZE(ueec_export_groups32, 6);
CHECK_SIZE(ueec_export_groups64, 10);

CHECK_SIZE(ueec_export_group16, 4);
CHECK_SIZE(ueec_export_group32, 6);
CHECK_SIZE(ueec_export_group64, 10);

CHECK_SIZE(ueec_export_info16, 3);
CHECK_SIZE(ueec_export_info32, 5);
CHECK_SIZE(ueec_export_info64, 9);

CHECK_SIZE(ueec_export_names16, 4);
CHECK_SIZE(ueec_export_names32, 6);
CHECK_SIZE(ueec_export_names64, 10);

CHECK_SIZE(ueec_export_flat16, 6);
CHECK_SIZE(ueec_export_flat32, 10);
CHECK_SIZE(ueec_export_flat64, 18);

CHECK_SIZE(ueec_export_count16, 4);
CHECK_SIZE(ueec_export_count32, 6);
CHECK_SIZE(ueec_export_count64, 10);

CHECK_SIZE(ueec_export_ordinal16, 5);
CHECK_SIZE(ueec_export_ordinal32, 9);
CHECK_SIZE(ueec_export_ordinal64, 17);

CHECK_SIZE(ueec_import, 4);

CHECK_SIZE(ueec_import_entry16, 5);
CHECK_SIZE(ueec_import_entry32, 9);
CHECK_SIZE(ueec_import_entry64, 17);

int main(void)
{
    puts("UEEC v3.0 base headers: PASS");
    puts("UEEC v2.0 relocation layouts: PASS");
    puts("UEEC v2.0 export layouts: PASS");
    puts("UEEC v2.0 import layouts: PASS");
    puts("All 35 static layout assertions: PASS");

    return 0;
}

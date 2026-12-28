    .set noreorder

#include "pspstub.s"

    STUB_START  "SystemCtrlForUser",0x40090000,0x00030005
    STUB_FUNC   0x5A35C948,sctrlSESetUmdFile
    STUB_FUNC   0xBC939DC1,sctrlSESetBootConfFileIndex
    STUB_FUNC   0x2D10FB28,sctrlKernelLoadExecVSHWithApitype
    STUB_END

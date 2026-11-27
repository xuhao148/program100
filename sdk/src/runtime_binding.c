#include "cw/program_api.h"
uintptr_t cw_target_CW_Runtime_BasicExecute;
uintptr_t cw_target_CW_Runtime_DynamicGraphPlay;
uintptr_t cw_target_CW_Runtime_ListResultView;
uintptr_t cw_target_CW_Runtime_StatisticsResultView;
void CW_BindRuntimeFunctions(uintptr_t relocated_base)
{
    cw_target_CW_Runtime_BasicExecute = relocated_base + 0x2fd2u;
    cw_target_CW_Runtime_DynamicGraphPlay = relocated_base + 0x9c778u;
    cw_target_CW_Runtime_ListResultView = relocated_base + 0x916a4u;
    cw_target_CW_Runtime_StatisticsResultView = relocated_base + 0x210bcu;
}

/* Community names, CG100 OS 2.00, 32-bit big-endian SH Hitachi ABI. */
#ifndef CW_PROGRAM_API_H
#define CW_PROGRAM_API_H
#include <stddef.h>
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif

/* OS 2.00 ROM 0x802B7702; opaque pointers retain the caller-owned native layout. */
int CW_BasicEditor_InitializeLayout(void *,int *,const uint8_t *,unsigned,int);

/* OS 2.00 ROM 0x802B7AC8; opaque pointers retain the caller-owned native layout. */
void CW_BasicEditor_ReleaseLayout(void *);

/* OS 2.00 ROM 0x802B844A; opaque pointers retain the caller-owned native layout. */
void CW_BasicOutput_Draw(void *);

/* OS 2.00 ROM 0x802B8402; opaque pointers retain the caller-owned native layout. */
void CW_BasicOutput_Initialize(void *,int);

/* OS 2.00 ROM 0x80337AE4; opaque pointers retain the caller-owned native layout. */
int CW_BasicResult_SetError(int,void *);

/* OS 2.00 ROM 0x802A53DC; opaque pointers retain the caller-owned native layout. */
int CW_Basic_LoadText(const uint16_t *,uint8_t *,int,int *,void(*)(int,int),int *);

/* OS 2.00 ROM 0x802A53F8; opaque pointers retain the caller-owned native layout. */
int CW_Basic_SaveText(const uint16_t *,const uint8_t *,int,int *,void(*)(int,int),int);

/* OS 2.00 ROM 0x8033E3BA; opaque pointers retain the caller-owned native layout. */
void CW_Basic_SetGridViewActive(int);

/* OS 2.00 ROM 0x80073DCE; opaque pointers retain the caller-owned native layout. */
void CW_Bdisp_EnableColor(int);

/* OS 2.00 ROM 0x80073E14; opaque pointers retain the caller-owned native layout. */
int CW_Bdisp_IsColorEnabled(void);

/* OS 2.00 ROM 0x8007A2D4; opaque pointers retain the caller-owned native layout. */
void CW_Bdisp_PutDisp_DD(void);

/* OS 2.00 ROM 0x8007AC3C; opaque pointers retain the caller-owned native layout. */
void CW_Bdisp_WriteGraphVRAM_WB(const void *);

/* OS 2.00 ROM 0x80333A4E; opaque pointers retain the caller-owned native layout. */
int CW_Bfile_CloseFile_OS(int);

/* OS 2.00 ROM 0x80333EF0; opaque pointers retain the caller-owned native layout. */
int CW_Bfile_CreateEntry_OS(const uint16_t *,int,uint32_t *);

/* OS 2.00 ROM 0x80334212; opaque pointers retain the caller-owned native layout. */
int CW_Bfile_DeleteEntry(const uint16_t *);

/* OS 2.00 ROM 0x80334950; opaque pointers retain the caller-owned native layout. */
int CW_Bfile_FindClose(int);

/* OS 2.00 ROM 0x803345C8; opaque pointers retain the caller-owned native layout. */
int CW_Bfile_FindFirst(const uint16_t *,int *,uint16_t *,void *);

/* OS 2.00 ROM 0x80334846; opaque pointers retain the caller-owned native layout. */
int CW_Bfile_FindNext(int,uint16_t *,void *);

/* OS 2.00 ROM 0x80333B04; opaque pointers retain the caller-owned native layout. */
int CW_Bfile_GetFileSize_OS(int);

/* OS 2.00 ROM 0x803358A6; opaque pointers retain the caller-owned native layout. */
void CW_Bfile_NameToStr_ncpy(char *,const uint16_t *,uint32_t);

/* OS 2.00 ROM 0x803338D0; opaque pointers retain the caller-owned native layout. */
int CW_Bfile_OpenFile_OS(const uint16_t *,int,int);

/* OS 2.00 ROM 0x80333DC2; opaque pointers retain the caller-owned native layout. */
int CW_Bfile_ReadFile_OS(int,void *,int,int);

/* OS 2.00 ROM 0x803341C2; opaque pointers retain the caller-owned native layout. */
int CW_Bfile_RenameEntry(const uint16_t *,const uint16_t *);

/* OS 2.00 ROM 0x80333C6C; opaque pointers retain the caller-owned native layout. */
int CW_Bfile_SeekFile_OS(int,int);

/* OS 2.00 ROM 0x803358EC; opaque pointers retain the caller-owned native layout. */
void CW_Bfile_StrToName_ncpy(uint16_t *,const char *,uint32_t);

/* OS 2.00 ROM 0x80333F9E; opaque pointers retain the caller-owned native layout. */
int CW_Bfile_WriteFile_OS(int,const void *,int);

/* OS 2.00 ROM 0x80238D04; opaque pointers retain the caller-owned native layout. */
void CW_Bkey_ClearEventQueue(void);

/* OS 2.00 ROM 0x801D2AD4; opaque pointers retain the caller-owned native layout. */
int CW_Bkey_GetAllFlags(void);

/* OS 2.00 ROM 0x801D2ADA; opaque pointers retain the caller-owned native layout. */
void CW_Bkey_SetAllFlags(int);

/* OS 2.00 ROM 0x801D2B34; opaque pointers retain the caller-owned native layout. */
void CW_Bkey_SetModifierState(int);

/* OS 2.00 ROM 0x802957B4; opaque pointers retain the caller-owned native layout. */
void * CW_Capture_BuildPath(int,int,void *,int);

/* OS 2.00 ROM 0x802966C0; opaque pointers retain the caller-owned native layout. */
int CW_Capture_Decode(int,void *);

/* OS 2.00 ROM 0x802955EC; opaque pointers retain the caller-owned native layout. */
void CW_Capture_DrawDecoded(int,void *);

/* OS 2.00 ROM 0x80296484; opaque pointers retain the caller-owned native layout. */
int CW_Capture_ReadHeader(int,void *);

/* OS 2.00 ROM 0x80296612; opaque pointers retain the caller-owned native layout. */
int CW_Capture_ReadImageInfo(int,void *);

/* OS 2.00 ROM 0x80295688; opaque pointers retain the caller-owned native layout. */
int CW_Capture_Recall(int);

/* OS 2.00 ROM 0x80331C74; opaque pointers retain the caller-owned native layout. */
void CW_ClearStatusContent(int);

/* OS 2.00 ROM 0x80072D74; opaque pointers retain the caller-owned native layout. */
void CW_ConvertResultFraction(const void *,char *,uint8_t *,int);

/* OS 2.00 ROM 0x8007C058; opaque pointers retain the caller-owned native layout. */
uint32_t CW_DefineStatusAreaFlags(int,uint32_t,void *,void *);

/* OS 2.00 ROM 0x80331ABA; opaque pointers retain the caller-owned native layout. */
void CW_DefineStatusMessage(const char *,int,int,int);

/* OS 2.00 ROM 0x80331CE0; opaque pointers retain the caller-owned native layout. */
void CW_DisplayStatusArea(void);

/* OS 2.00 ROM 0x802AA278; opaque pointers retain the caller-owned native layout. */
void CW_DrawProgramHeader(const char *,int);

/* OS 2.00 ROM 0x8013D17C; opaque pointers retain the caller-owned native layout. */
int CW_DynamicGraph_AnalyzeVariables(void *,int *);

/* OS 2.00 ROM 0x8013D3E6; opaque pointers retain the caller-owned native layout. */
int CW_DynamicGraph_LoadSettings(void *);

/* OS 2.00 ROM 0x8013D064; opaque pointers retain the caller-owned native layout. */
void ** CW_DynamicGraph_PrepareFrames(void *,int *,int *);

/* OS 2.00 ROM 0x8013D35C; opaque pointers retain the caller-owned native layout. */
int CW_DynamicGraph_SaveSettings(void *);

/* OS 2.00 ROM 0x8007C032; opaque pointers retain the caller-owned native layout. */
int CW_EnableStatusArea(int);

/* OS 2.00 ROM 0x800721EA; opaque pointers retain the caller-owned native layout. */
void * CW_FormatBasicResult(const void *,char *,int *,uint8_t *);

/* OS 2.00 ROM 0x80071F48; opaque pointers retain the caller-owned native layout. */
void CW_FormatValueForGrid(const void *,char *,uint8_t *);

/* OS 2.00 ROM 0x802394BC; opaque pointers retain the caller-owned native layout. */
int CW_GetBuiltinMessage(int,const char **,int,uint16_t *);

/* OS 2.00 ROM 0x80251B98; opaque pointers retain the caller-owned native layout. */
int CW_GetHeapAllocationClass(void);

/* OS 2.00 ROM 0x801D2BBA; opaque pointers retain the caller-owned native layout. */
int CW_GetKey(int *);

/* OS 2.00 ROM 0x802382FE; opaque pointers retain the caller-owned native layout. */
int CW_GetKeyWait(int *,int *,int,int,int,uint16_t *);

/* OS 2.00 ROM 0x8005BF5C; opaque pointers retain the caller-owned native layout. */
int CW_GetSetupSetting(int);

/* OS 2.00 ROM 0x8007569E; opaque pointers retain the caller-owned native layout. */
void * CW_GetVRAMAddress(void);

/* OS 2.00 ROM 0x80115C9C; opaque pointers retain the caller-owned native layout. */
int CW_GraphDisplayStateControl(int,int);

/* OS 2.00 ROM 0x80115D26; opaque pointers retain the caller-owned native layout. */
void CW_Graph_RequestLowColorDisplay(int);

/* OS 2.00 ROM 0x801EC674; opaque pointers retain the caller-owned native layout. */
void CW_Graph_SetAuxiliaryBuffer(void *);

/* OS 2.00 ROM 0x801EC686; opaque pointers retain the caller-owned native layout. */
void CW_Graph_SetMainBuffer(void *);

/* OS 2.00 ROM 0x801EC6A2; opaque pointers retain the caller-owned native layout. */
void CW_Graph_SetSecondaryBuffer(void *);

/* OS 2.00 ROM 0x802293DC; opaque pointers retain the caller-owned native layout. */
int CW_IsLeadByte(int);

/* OS 2.00 ROM 0x8025BB3C; opaque pointers retain the caller-owned native layout. */
int CW_MCSDelVar2(const uint8_t *,const uint8_t *);

/* OS 2.00 ROM 0x8025B166; opaque pointers retain the caller-owned native layout. */
int CW_MCS_CreateDirectory(const uint8_t *);

/* OS 2.00 ROM 0x8025A30E; opaque pointers retain the caller-owned native layout. */
int CW_MCS_DeleteItemBytes(const uint8_t *,const uint8_t *,uint32_t,uint32_t);

/* OS 2.00 ROM 0x80258F96; opaque pointers retain the caller-owned native layout. */
int CW_MCS_FindDirectory(const uint8_t *,void *,uint8_t *);

/* OS 2.00 ROM 0x8025926E; opaque pointers retain the caller-owned native layout. */
int CW_MCS_FindItem(const uint8_t *,const uint8_t *,uint8_t *,void *,uint8_t **,uint32_t *);

/* OS 2.00 ROM 0x80259FBE; opaque pointers retain the caller-owned native layout. */
int CW_MCS_InsertItemBytes(const uint8_t *,const uint8_t *,uint32_t,uint32_t,int);

/* OS 2.00 ROM 0x80259D88; opaque pointers retain the caller-owned native layout. */
int CW_MCS_RenameItem(const uint8_t *,const uint8_t *,const uint8_t *);

/* OS 2.00 ROM 0x80259388; opaque pointers retain the caller-owned native layout. */
int CW_MCS_WriteItem(const uint8_t *,const uint8_t *,int,uint32_t,const void *);

/* OS 2.00 ROM 0x8025A260; opaque pointers retain the caller-owned native layout. */
int CW_MCS_WriteItemBytes(const uint8_t *,const uint8_t *,uint32_t,uint32_t,const void *);

/* OS 2.00 ROM 0x80256152; opaque pointers retain the caller-owned native layout. */
void CW_MatrixGrid_Draw(int,void *,const char *);

/* OS 2.00 ROM 0x802554DE; opaque pointers retain the caller-owned native layout. */
void CW_MatrixGrid_HandleKey(void *,int,const char *);

/* OS 2.00 ROM 0x80257056; opaque pointers retain the caller-owned native layout. */
int CW_Matrix_GetDimensions(int,int *,int *);

/* OS 2.00 ROM 0x80257196; opaque pointers retain the caller-owned native layout. */
int CW_Matrix_GetElement(int,int,int,void *);

/* OS 2.00 ROM 0x80095318; opaque pointers retain the caller-owned native layout. */
void CW_Number_FromDecimalString(const char *,void *);

/* OS 2.00 ROM 0x80236B78; opaque pointers retain the caller-owned native layout. */
void CW_OpCodeToStr(int,char *);

/* OS 2.00 ROM 0x80076BB4; opaque pointers retain the caller-owned native layout. */
int CW_PrintCXY(int,int,const char *,int,int,int,int,int,int);

/* OS 2.00 ROM 0x802A5B10; opaque pointers retain the caller-owned native layout. */
void CW_PrintTokenString(const char *,int);

/* OS 2.00 ROM 0x80075ACC; opaque pointers retain the caller-owned native layout. */
void CW_Print_OS(const char *,int,int);

/* OS 2.00 ROM 0x8029A518; opaque pointers retain the caller-owned native layout. */
void CW_ProgressBar2(const unsigned char *,int,int);

/* OS 2.00 ROM 0x8007C058; opaque pointers retain the caller-owned native layout. */
/* Use mode 3 only: restore flags and read the supplied state bytes. */
uint32_t CW_RestoreStatusAreaFlags(int,uint32_t,const void *,const void *);

/* OS 2.00 ROM 0x802A0D38; opaque pointers retain the caller-owned native layout. */
int CW_RunPopupMenu(const void *);

/* runtime relocation, offset 0x2fd2; opaque pointers retain the caller-owned native layout. */
int CW_Runtime_BasicExecute(uint8_t **,int,void *,void *);

/* runtime relocation, offset 0x9c778; opaque pointers retain the caller-owned native layout. */
int CW_Runtime_DynamicGraphPlay(int,int,void *,void **);

/* runtime relocation, offset 0x916a4; opaque pointers retain the caller-owned native layout. */
int CW_Runtime_ListResultView(int,int,int *);

/* runtime relocation, offset 0x210bc; opaque pointers retain the caller-owned native layout. */
int CW_Runtime_StatisticsResultView(int,int *);

/* OS 2.00 ROM 0x802D9F9E; opaque pointers retain the caller-owned native layout. */
int CW_ScrollbarKnob(const void *);

/* OS 2.00 ROM 0x8005BF66; opaque pointers retain the caller-owned native layout. */
void CW_SetSetupSetting(int,int);

/* OS 2.00 ROM 0x80331A18; opaque pointers retain the caller-owned native layout. */
uint32_t CW_SetStatusAreaFlags(uint32_t,int);

/* OS 2.00 ROM 0x80073496; opaque pointers retain the caller-owned native layout. */
void CW_ShiftResultEngineering(const void *,char *,int,uint8_t *);

/* OS 2.00 ROM 0x8007C19A; opaque pointers retain the caller-owned native layout. */
int CW_StatusGlyphControl(int,int,void *);

/* OS 2.00 ROM 0x8007C19A; opaque pointers retain the caller-owned native layout. */
/* Use mode 2 only: restore glyph metadata from the supplied buffer. */
int CW_StatusGlyph_Set(int,int,const void *);

/* OS 2.00 ROM 0x8007C0D6; opaque pointers retain the caller-owned native layout. */
const char * CW_StatusMessageControl(int,const char *,void *);

/* OS 2.00 ROM 0x8007C0D6; opaque pointers retain the caller-owned native layout. */
/* Use mode 2 only: restore the supplied message and format metadata. */
const char * CW_StatusMessage_Set(int,const char *,const void *);

/* OS 2.00 ROM 0x80075A10; opaque pointers retain the caller-owned native layout. */
void CW_TextCursor_Enable(int);

/* OS 2.00 ROM 0x80075A22; opaque pointers retain the caller-owned native layout. */
int CW_TextCursor_GetState(void *);

/* OS 2.00 ROM 0x80075A1C; opaque pointers retain the caller-owned native layout. */
void CW_TextCursor_SetFlashControl(uint32_t);

/* OS 2.00 ROM 0x800759B0; opaque pointers retain the caller-owned native layout. */
int CW_TextCursor_SetPosition(int,int);

/* OS 2.00 ROM 0x800759E2; opaque pointers retain the caller-owned native layout. */
int CW_TextCursor_SetStyle(int);

/* OS 2.00 ROM 0x80073264; opaque pointers retain the caller-owned native layout. */
void CW_ToggleResultFractionDecimal(const void *,char *,uint8_t *,int);

/* OS 2.00 ROM 0x80257050; opaque pointers retain the caller-owned native layout. */
int CW_Vector_GetDimensions(int,int *,int *);

/* OS 2.00 ROM 0x80257184; opaque pointers retain the caller-owned native layout. */
int CW_Vector_GetElement(int,int,int,void *);

/* OS 2.00 ROM 0x802A5434; opaque pointers retain the caller-owned native layout. */
void CW_locate_OS(int,int);

/* OS 2.00 ROM 0x803664D4; opaque pointers retain the caller-owned native layout. */
void CW_sys_free(void *);

/* OS 2.00 ROM 0x80366708; opaque pointers retain the caller-owned native layout. */
void * CW_sys_malloc(size_t);

/* OS 2.00 ROM 0x803672C8; opaque pointers retain the caller-owned native layout. */
void * CW_sys_realloc(void *,int);

/* Bind only after relocation and instruction-cache synchronization. */
void CW_BindRuntimeFunctions(uintptr_t relocated_base);
#ifdef __cplusplus
}
#endif
#endif

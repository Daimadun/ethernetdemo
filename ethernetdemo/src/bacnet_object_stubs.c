#include <stdint.h>

/* ================= LOOP ================= */
void Loop_Init(void) {}
void Loop_Timer(void) {}
void Loop_Write_Property(void) {}
void Loop_Property_Lists(void) {}
void Loop_Create(void) {}
void Loop_Delete(void) {}

/* ================= PROGRAM ================= */
void Program_Init(void) {}
int Program_Count(void) { return 0; }
unsigned Program_Index_To_Instance(unsigned idx) { (void)idx; return 0; }
int Program_Valid_Instance(unsigned instance) { (void)instance; return 0; }
const char *Program_Object_Name(unsigned instance) { (void)instance; return ""; }
void Program_Read_Property(void) {}
void Program_Write_Property(void) {}
void Program_Property_Lists(void) {}
void Program_Create(void) {}
void Program_Delete(void) {}
void Program_Timer(void) {}

/* ================= CHANNEL ================= */
void Channel_Init(void) {}
int Channel_Count(void) { return 0; }
unsigned Channel_Index_To_Instance(unsigned idx) { (void)idx; return 0; }
int Channel_Valid_Instance(unsigned instance) { (void)instance; return 0; }
const char *Channel_Object_Name(unsigned instance) { (void)instance; return ""; }
void Channel_Read_Property(void) {}
void Channel_Write_Property(void) {}
void Channel_Property_Lists(void) {}
void Channel_Timer(void) {}

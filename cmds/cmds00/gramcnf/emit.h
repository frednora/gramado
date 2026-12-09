// emit.h

#ifndef __GRAMCNF_EMIT_H
#define __GRAMCNF_EMIT_H    1

extern char function_main_buffer[512];
extern char save_symbol[32];


void emit_label(void);
void emit_function(void);
void emit_exit(void);
void emit_break(void);

void concat_into_outfile(void);

#endif  


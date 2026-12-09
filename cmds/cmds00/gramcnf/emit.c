// emit.c

#include "gramcnf.h"

char function_main_buffer[512];
char save_symbol[32];



void emit_label(void)
{
    strcat (TEXT,";[LABEL]\n");
    strcat (TEXT,"segment .text\n");
    strcat (TEXT,"_");
    strcat (TEXT, save_symbol);
    strcat (TEXT,":\n");
}

void emit_function(void)
{
    strcat (TEXT,";[FUNCTION] (\n");
    strcat (TEXT,"segment .text \n");
    strcat (TEXT,"_");
    strcat (TEXT, save_symbol);
    strcat (TEXT,":\n");
}

void emit_exit(void)
{
    // Emit assembly or marker
    strcat(TEXT, ";[EXIT]\n");
    strcat(TEXT, "  ; program requested exit\n");
}

void emit_break(void)
{
    // Emit assembly or marker
    strcat(TEXT, ";[BREAK]\n");
    strcat(TEXT, "  ; program requested break\n");
}


// Generate content for the output file
void concat_into_outfile(void)
{

// Incluindo no arquivo de output os segmentos.
    strcat ( outfile, TEXT );
    strcat ( outfile, DATA );
    strcat ( outfile, BSS );
}



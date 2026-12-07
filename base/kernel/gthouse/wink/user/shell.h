// shell.h
// Embedded kernel console. (emergency shell)
// ring 0. Inside kernel image.
// Created by Fred Nora.

#ifndef __WINK_SHELL_H
#define __WINK_SHELL_H    1

// Kernel-side syscall wrapper
unsigned long sys_change_boot_menu_option(unsigned long value);

int shellParseCommandLine(char *cmdline_address, size_t buffer_size);
int wink_parse_command(char *cmdline_address, size_t buffer_size);

#endif  


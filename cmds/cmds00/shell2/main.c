// shell2.bin - Minimal STDIN/STDOUT Shell for Gramado OS

#include <types.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <unistd.h>
#include <rtl/gramado.h>
#include <sys/wait.h>

#include <sys/utsname.h>

//#include "shell.h"


static int __no_pipes = TRUE;

static int __fd_input = -1;
static int __fd_stdout = -1;
static int __fd_stderr = -1;


static void do_create_stuff(void);
static void do_mem(void);
static void do_show_version(void);
static void do_pwd(void);

static void reset_prompt(void);
static void process_run_command(const char *cmdline, int use_pipes);


// =====================================================

static void do_create_stuff(void)
{

    // #important: This way the syscall fails
    // static const char *file00 = "newfile.txt";
    // static const char *dir00  = "newdir";

    // #important: This way the syscall works
    char file00[64];
    char dir00[64];

    memset(file00, 0, 64);
    memset(dir00, 0, 64);

    strcat(file00, "newfile.txt");
    strcat(dir00,  "newdir");

    printf("r3: %x\n", file00);
    rtl_create_empty_file(file00);

    printf("r3: %x\n", dir00);
    rtl_create_empty_directory(dir00);
}

//====================================================
// do_mem()
// Memory information
//====================================================

static void do_mem(void)
{
    unsigned long total_kb = 0;

    printf("\n");
    printf("Memory Information\n");
    printf("----------------------------------------\n");

    // Total installed memory.
    total_kb = rtl_memory_size_in_kb();

    printf("Total Memory:        %lu KB\n", total_kb);
    printf("Total Memory:        %lu MB\n", total_kb / 1024);

    // Optional future metrics.
    printf("\n");

    //printf("Metric[200]:         %lu\n",
        //rtl_get_system_metrics(200));

    //printf("Metric[201]:         %lu\n",
        //rtl_get_system_metrics(201));

    //printf("Metric[202]:         %lu\n",
        //rtl_get_system_metrics(202));

    //printf("Metric[203]:         %lu\n",
        //rtl_get_system_metrics(203));

    printf("----------------------------------------\n");
    printf("\n");
}


static void do_show_version(void)
{
    struct utsname un;

    if (uname(&un) < 0)
    {
        printf("ver: uname() failed\n");
        return;
    }

    printf("\n");

    printf("System Name : %s\n", un.sysname);
    printf("Release     : %s\n", un.release);
    printf("Version     : %s\n", un.version);
    printf("Machine     : %s\n", un.machine);
    printf("Node Name   : %s\n", un.nodename);

    if (strlen(un.domainname) > 0)
        printf("Domain Name : %s\n", un.domainname);

    printf("\n");
}

static void do_pwd(void)
{
    char buf[64];
    const size_t BufferSize = 64;
    // unsigned long Status;

    // printf("do_pwd()\n");

    memset(buf, 0, BufferSize);

// Service 190 - Get the cwd string for the current process.
    // Status = sc80(190, buf, BufferSize, 0);
    // printf("Status = %lu\n", Status);
    // printf("cwd={%s}\n", buf);

// #test:
// Using libc
// Good. Its working.

    if ( getcwd(buf, BufferSize) == NULL )
    {
        printf("on getcwd()\n");
    }

    printf("cwd={%s}\n", buf);
}


//====================================================
// Reset prompt buffer
//====================================================

static void reset_prompt(void)
{
    memset(prompt, 0, sizeof(prompt));
    prompt_pos = 0;
}

//====================================================
// Send prompt to terminal (stdout)
//====================================================

static void show_prompt(void)
{
    const char *MyString = "shell2.bin-$ ";

    //write(1, "$ ", 2);
    write(1, MyString, 13);
}

//====================================================
// Local worker: run a command line, feed stdin, launch child
//====================================================

static void process_run_command(const char *cmdline, int use_pipes)
{
    if (cmdline == NULL || *cmdline == '\0')
        return;

    // Make a local copy since strtok modifies the string
    char local_cmd[128];
    memset(local_cmd, 0, sizeof(local_cmd));
    strncpy(local_cmd, cmdline, sizeof(local_cmd)-1);

    // Extract program name
    char filename[64];
    memset(filename, 0, sizeof(filename));
    char *token = strtok(local_cmd, " \t");
    if (token != NULL) {
        strncpy(filename, token, sizeof(filename)-1);
    }

    // Feed stdin with the full command line
    //write(STDIN_FILENO, cmdline, strlen(cmdline));
    //write(STDIN_FILENO, "\n", 1);

/*
    // #backup: Old way. (it's working)
    // Inject cmdline: The kernel passes it to the child.
    sc82(610, cmdline, cmdline, cmdline);
    // Launch child with just the filename
    int tid = rtl_clone_and_execute_return_tid(filename);
*/

    // #test
    // It passes the cmdline, clone it and return the child's tid.
    int tid = 
        rtl_clone_and_execute_return_tid_ex (
            filename, cmdline );

    // Report result
    if (tid < 0) {
        write(STDOUT_FILENO, "shell2: failed to launch\n", 24);
        write(1, "\n", 1);  // Go to the next line
    } else {

        // #debug
        char msg[64];
        sprintf(msg, "shell2: launched tid=%d\n", tid);
        write(STDOUT_FILENO, msg, strlen(msg));

        // Tell the kernel the child is now foreground 
        sc82(411, tid, tid, tid);

        printf("Waiting ...\n");
        int _status;
        // #bugbug: We need the child's pid here
        // waitpid( pid?, &_status, 0);

        // #test: Wait for a given thread
        rtl_join_thread(tid);

        printf("Waked ...\n");
    
        // Exit the shell right after a positive launch 
        // exit(0);
        // while(1){}
    }
}


//====================================================
// Process a completed command
//====================================================

// Process a command line present in prompt[].
static void process_command(void)
{
    char *argv[16];   // up to 16 args
    int argc = 0;

// ------------
// Tokenize input line
    char *token = strtok(prompt, " \t");
    while (token != NULL && argc < 16) 
    {
        argv[argc++] = token;
        token = strtok(NULL, " \t");
    };
    argv[argc] = NULL;  // terminate list
// ------------

    if (argc == 0) 
    {
        // empty line
        //reset_prompt();
        //show_prompt();
        return;
    }

    // Built-in commands
    if (strcmp(argv[0], "about") == 0) {

        write(1, "shell2: minimal stdin/stdout shell\n", 34);
        write(1, "\n", 1);  // Go to the next line

        // do_create_stuff();
        return;

    }
    else if (strcmp(argv[0], "help") == 0) {

        write(1, "shell2: commands: about, help, run\n", 34);
        write(1, "\n", 1);  // Go to the next line
        //printf("HELP\n");
        return;
    }
    else if (strcmp(argv[0], "msg1") == 0) {

        // IN: PID for init process, msgcode, sig, sig.
        rtl_post_to_tid( 0, 44888, 1234, 5678 );
        return;

    }
    else if (strcmp(argv[0], "run") == 0 && argc > 1) {

        // Build the command line string from argv[1..]
        char cmdline[128];
        memset(cmdline, 0, sizeof(cmdline));

        // Copy the program name
        strncpy(cmdline, argv[1], sizeof(cmdline)-1);

        // Append extra args if any
        int it=0;
        for (it = 2; it < argc; it++) {
            strncat(cmdline, " ", sizeof(cmdline)-strlen(cmdline)-1);
            strncat(cmdline, argv[it], sizeof(cmdline)-strlen(cmdline)-1);
        }

        // Call the worker
        process_run_command(cmdline, FALSE);

        return;
    }
    else if (strcmp(argv[0], "run2") == 0 && argc > 1) {
        char __filename_local_buffer[64];
        memset(__filename_local_buffer, 0, sizeof(__filename_local_buffer));

        // Copy argument safely
        strncpy(__filename_local_buffer, argv[1], sizeof(__filename_local_buffer)-1);

        // Trim trailing newline or spaces
        size_t len = strlen(__filename_local_buffer);
        while (len > 0 && 
              (__filename_local_buffer[len-1] == '\n' || 
               __filename_local_buffer[len-1] == '\r' || 
               __filename_local_buffer[len-1] == ' ')) 
        {
            __filename_local_buffer[--len] = '\0';
        }

        // Now call Gramado's launcher
        rtl_clone_and_execute(__filename_local_buffer);

        return;
    }
    else if (strcmp(argv[0], "mkdir") == 0 && argc > 1)
    {
        char dirname[64];

        memset(dirname, 0, sizeof(dirname));
        strncpy(dirname, argv[1], sizeof(dirname)-1);

        // Trim trailing spaces/newlines
        size_t len = strlen(dirname);
        while (len > 0 &&
            (dirname[len-1] == '\n' ||
            dirname[len-1] == '\r' ||
            dirname[len-1] == ' '))
        {
            dirname[--len] = '\0';
        }

        rtl_create_empty_directory(dirname);

        return;
    }
    else if (strcmp(argv[0], "mkfile") == 0 && argc > 1)
    {
        char filename[64];

        memset(filename, 0, sizeof(filename));
        strncpy(filename, argv[1], sizeof(filename)-1);

        // Trim trailing spaces/newlines
        size_t len = strlen(filename);
        while (len > 0 &&
            (filename[len-1] == '\n' ||
            filename[len-1] == '\r' ||
            filename[len-1] == ' '))
        {
            filename[--len] = '\0';
        }

        rtl_create_empty_file(filename);

        return;

    } 
    else if (strcmp(argv[0], "mem") == 0)
    {
        do_mem();
        return;
    }
    else if (strcmp(argv[0], "ver") == 0)
    {
        do_show_version();
        return;
    }
    else if (strcmp(argv[0], "pwd") == 0)
    {
        do_pwd();
        return;
    }
    else {
        write(1, "shell2: unknown command\n", 24);
        write(1, "\n", 1);  // Go to the next line

        /*
        while (1){
        // =================================================
        unsigned long j1 = rtl_jiffies();
        printf("Initial jiffies: %d\n", j1);

        // Voluntarily yield CPU
        //rtl_yield();

        rtl_sleep_until(4000);

        // After yield, check jiffies again
        unsigned long j2 = rtl_jiffies();
        printf("After yield jiffies: %d\n", j2);
        // ==================================================
        }
        */

        // #ps: This is working
        //rtl_sleep_until(2000);  // 2 sec
        //rtl_sleep_until(4000);  // 4 sec

        return;
    }

    //reset_prompt();
    //show_prompt();
}

//====================================================
// Worker loop: read from stdin, echo, accumulate
//====================================================

static void shell_worker(void)
{
    char buf[1];
    int C = 0;

    show_prompt();

    while (1)
    {
        if (read(0, buf, 1) > 0)
        {
            C = (int) buf[0];

            // Printable ASCII
            if (C >= 0x20 && C <= 0x7E)
            {
                // Echo char back to the terminal or kernel console
                write(1, &buf[0], 1);

                // Inject it into the command line buffer.
                if (prompt_pos < sizeof(prompt)-1)
                {
                    prompt[prompt_pos++] = C;
                    prompt[prompt_pos] = 0;
                }
            }

            // BACKSPACE
            else if (C == 0x7F || C == 0x08)
            {
                if (prompt_pos > 0) {
                    prompt_pos--;
                    prompt[prompt_pos] = 0;
                    write(1, "\b \b", 3);
                }
            }

            // ENTER
            else if (C == '\n' || C == '\r')
            {
                write(1, "\n", 1);  // Go to the next line
                process_command();
                reset_prompt();
                show_prompt();
            }
        }
    };
}

//====================================================
// main()
//====================================================

int main(int argc, char *argv[])
{
    __no_pipes = TRUE;  // No pipes needed for now

    __fd_input  = STDIN_FILENO;
    __fd_stdout = STDOUT_FILENO;
    __fd_stderr = STDERR_FILENO;

    // printf ("shell2.bin: Hello world!\n");
    // printf ("table size: %d\n", getdtablesize());

    reset_prompt();
    shell_worker();

    return EXIT_SUCCESS;
}

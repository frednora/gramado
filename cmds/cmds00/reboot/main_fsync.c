/*
 * fsynctst.c
 *
 * First Gramado fsync() test.
 */

#include <sys/types.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <fcntl.h>
#include <unistd.h>

int main(int argc, char *argv[])
{
    int fd = -1;
    int ret = -1;
    char message[] = "Hello from fsync() test!\n";

    printf("fsynctst: begin\n");

    fd = open("fsync00.txt", O_CREAT, "w+");
    // fd = (int) open("fox.txt", 0, "a+");

    if (fd < 0){
        printf("open failed\n");
        return EXIT_FAILURE;
    }

    printf("fd=%d\n", fd);

    lseek(fd, 0, SEEK_SET);

    ret = write(fd, message, strlen(message));

    printf("write()=%d\n", ret);

    ret = fsync(fd);

    printf("fsync()=%d\n", ret);

    /*
     * At this point the file should be
     * committed to disk.
     */

    printf("file synchronized\n");

    // close(fd);

    printf("done\n");

    return EXIT_SUCCESS;
}

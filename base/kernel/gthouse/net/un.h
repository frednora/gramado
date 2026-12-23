// un.h
// Socket address for unix style.
// socket support for the base kernel.
// ring0
// 2020 - Created by Fred Nora.

#ifndef __NET_UN_H
#define __NET_UN_H    1

//#test
// #bugbug
// It needs to be 16bit.
// normally define in ansi.h
/* socket address family */
typedef __uint8_t  __sa_family_t;

//#test
// #bugbug: 
// It needs to be 16bit.
#ifndef sa_family_t
typedef __sa_family_t  sa_family_t;
#define sa_family_t  __sa_family_t
#endif


#define UNIX_PATH_MAX  108

// It is the Unix domain socket address structure, 
// used for local inter-process communication (IPC) 
// via filesystem pathnames.
// + AF_UNIX (or AF_LOCAL)
// + Pathname (108 bytes on Linux; 104 on BSD/macOS)

struct sockaddr_un 
{
    uint16_t sun_family; 
    char sun_path[UNIX_PATH_MAX];
};

#endif   

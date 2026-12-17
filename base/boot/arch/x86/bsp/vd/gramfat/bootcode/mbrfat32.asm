; mbrfat32.asm
; Gramado MBR
; This file marks the beginning of the Gramado MBR Project
; 2005 - Created by Fred Nora

; What is this?
; This is the MBR for the Gramado Boot Loader.
; During the build time, a VHD disk is created using nasm,
; and at the beginning of the assembly code we have
; this MBR code.
; The disk size is 64MB. (FAT32 needs at least 65525 clusters,
; so a 32MB disk with 1 sector per cluster is too small.)
; The first partition is formatted with FAT32 file system.
; It has 512 bytes per sector and 1 sector per cluster.

; Purpose:
; The main goal of this code is loading BMGRAM.BIN,
; from the first partition to the main memory.
; It passes some parameters and jumps to the loaded file.

; Requires a 386+ and a BIOS with int 13h extensions.

; #important
; Do not change 'Segments' and 'Offsets' used here,
; it's kinda canonical.

;       +--------+
;       |FAT     | 0x6000:0x0200 (one sector, loaded on demand)
;       |--------|
;       |BMGRAM. |
;       |BIN     |
;       |--------| 0x0000:0x8000
;       |ROOT DIR| 0x07C0:0x0200 (one cluster, only while searching)
;       |--------|
;       |BOOT SEC| 0x07C0:0x0000
;       +--------+
; Stack: 0x8000:0xFFF0

; Do NOT change this thing
[ORG 0x0000]

; 16bit. 
; This is the MBR. 
; Used with legacy BIOS firmware.
[BITS 16]

; MBR's entry point.
; Jump to the real start routine.
stage1_main:
    jmp near GRAMADOINIT    ; 3 bytes, so the BPB starts at offset 11.

;; =============================================================
; Data

; Any FAT32 entry >= this value marks the end of a chain.
END_OF_CLUSTER  EQU  0x0FFFFFF8
CLUSTER_MASK    EQU  0x0FFFFFFF    ; The upper 4 bits are reserved.

SECTOR_SIZE     EQU  0x0200        ; Sector size in bytes

;-----------------

MBR_SEGMENT     EQU  0x07C0
MBR_OFFSET      EQU  0x0000  ; ORG 

; Operations with rootdir use 'ds' segment to access rootdir.
ROOTDIR_OFFSET  EQU  0x0200

IMAGE_SEGMENT   EQU  0x0000
IMAGE_OFFSET    EQU  0x8000

; We access fat using 'es' segment, not 'ds'.
FAT_SEGMENT     EQU  0x6000
FAT_OFFSET      EQU  0x0200

STACK_SEGMENT   EQU  0x8000
STACK_OFFSET    EQU  0xFFF0 

; ===================
; BPB (FAT32):
; These values MUST match the values used to build the volume.

; #ps: 
; Based in MS-DOS 1.25, MS-DOS 2.0 and MS-DOS 4.0 (MIT LICENSE)
; See:
; https://github.com/microsoft/MS-DOS

BUFFER_NAME:
    DB "MSDOS"    ; OS name
    DB "5.0"      ; OS version

; The BPB itself.
BPB:
BytesPerSector        dw SECTOR_SIZE  ; 0x0200=512
SectorsPerCluster     db 1            ; Sectors per cluster
ReservedSectors       dw 62           ; Reserved sectors 
TotalFATs             db 0x02         ; Number of FATs
MaxRootEntries        dw 0            ; Always 0 on FAT32.
TotalSectorsSmall     dw 0            ; Always 0 on FAT32.
MediaDescriptor       db 0xF8
SectorsPerFAT16       dw 0            ; Always 0 on FAT32.
SectorsPerTrack       dw 17
NumHeads              dw 4
; Hidden sectors.
; 1+1+3 ( mbr + vbr + reserved sectors depois do vbr)
HiddenSectors         dd 5
TotalSectorsLarge     dd 0  ; 131072 (64MB) Actually we want 32mb)
; FAT32 extension.
SectorsPerFAT32       dd 1008
ExtFlags              dw 0            ; 0 = all FATs are mirrored.
FSVersion             dw 0
RootCluster           dd 2            ; First cluster of the root dir.
FSInfoSector          dw 1
BackupBootSector      dw 6
BPBReserved           times 12 db 0
DriveNumber           db 0x80
Flags                 db 0x00
Signature             db 0x29

; #bugbug
; The MBR represents the disk, not the volume.
; Disk ID and Disk label.
DiskID     dd  0x980E63F5     ; 32bit
DiskLabel  db  "GRAMADODISK"  ; 11 bytes

; File system identification string. 
SystemID              db "FAT32   "
; =========================================
; End of BPB.


;=================================
; Start of a small data area.

; Runtime variables. To save space they don't live in the file:
; they use the RAM copy of partition entries 1, 2 and 3.
; (The disk is never written.) Zeroed at startup.
VARS            EQU  0x01CE
DAPSizeOfPacket EQU  VARS         ; byte (+ reserved byte)
DAPTransfer     EQU  VARS+2       ; word
DAPBuffer       EQU  VARS+4       ; dword
DAPStart        EQU  VARS+8       ; qword
fatstart        EQU  VARS+16      ; LBA of the first FAT.
datasector      EQU  VARS+20      ; LBA of the data area.
cluster         EQU  VARS+24      ; Current cluster.
fatsector       EQU  VARS+28      ; LBA of the FAT sector in the buffer.
VARS_SIZE       EQU  32

; ---------------------------
; Option 1: (Standard)
ImageName db  "BMGRAM  BIN"

; ---------------------------
; Option 2: (Experimental) Miami project.
; ImageName db  "MIAMI   BIN"
;=================================
; End of the data area.


;; =============================================================
;; Library

; -----------------------------------------
; 'R' = Root fail.
FAILURE:
    mov ax, 0x0E52  ; BIOS teletype, 'R'.
    int 0x10
    mov ah, 0x00
    int 0x16        ; Await keypress
    int 0x19        ; Warm boot computer


;; =============================================================
;; Loading support

; -----------------------------------------
; ClusterLBA:
; IN:  [cluster]
; OUT: eax = (cluster - 2) * sectors per cluster + datasector
;      cx  = sectors per cluster
ClusterLBA:
    mov eax, DWORD [cluster]
    sub eax, 2                          ; zero base cluster number
    movzx ecx, BYTE [SectorsPerCluster]
    mul ecx                             ; (clobbers edx)
    add eax, DWORD [datasector]
    RET

; -----------------------------------------
; ReadSectors:
; IN:
; Reads "cx" sectors from disk starting at LBA "eax" 
; into memory location "es:bx"
ReadSectors:
; #ps: 
; It goes to the next segment if it reaches the end of the current segment.
    mov DWORD [DAPStart], eax
.MAIN:
    mov di, 0x0005                      ; Tentativas.
.SECTORLOOP:
    mov WORD [DAPBuffer]  , bx
    mov WORD [DAPBuffer+2], es
    mov WORD [DAPTransfer], 1           ; The BIOS may change it on error.
    mov ah, 0x42
    mov dl, BYTE [DriveNumber]
    mov si, DAPSizeOfPacket
    int 0x13
    jnc  .__SUCCESS    ; Test for read error.

    xor  ax, ax        ; BIOS reset disk.
    int  0x13
    dec  di            ; Decrement error counter.
    jnz  .SECTORLOOP   ; Attempt to read again
    int  0x18

.__SUCCESS:
    ; Queue next buffer.
    add bx, SECTOR_SIZE
    jnz .NextSector
    ; Switching the segment.
    mov  ax, es
    add  ax, 0x1000
    mov  es, ax

.NextSector:
    inc  DWORD [DAPStart]               ; Queue next sector.
    loop  .MAIN
    RET

; -----------------------------------------------
; NextCluster:
; Follow the FAT chain, loading only the FAT sector we need.
; IN:  [cluster]
; OUT: [cluster] = next one. CF=0 if it was the last one.
; Preserves es:bx.
NextCluster:
    push es
    push bx

    mov eax, DWORD [cluster]
    mov di, ax
    and di, 0x007F              ; 128 entries per sector.
    shl di, 2                   ; 4 bytes per entry.
    shr eax, 7
    add eax, DWORD [fatstart]   ; LBA of the FAT sector.

    push WORD FAT_SEGMENT
    pop  es
    cmp eax, DWORD [fatsector]  ; Already in memory?
    je .cached
    mov DWORD [fatsector], eax
    push di
    mov bx, FAT_OFFSET
    mov cx, 1
    call ReadSectors
    pop di

.cached:
    mov eax, DWORD [es:FAT_OFFSET + di]
    and eax, CLUSTER_MASK
    mov DWORD [cluster], eax

    pop bx
    pop es
    cmp eax, END_OF_CLUSTER
    ret

; =============================================
; GRAMADOINIT:  (Real start)
; Start here 0x07C0:0.
GRAMADOINIT:

; Step1: Adjust segments and stack.
    cli
    mov ax, MBR_SEGMENT
    mov ds, ax
    mov es, ax
    mov ax, STACK_SEGMENT
    mov ss, ax
    mov sp, STACK_OFFSET
    sti
    cld                   ; lodsb and cmpsb must go forward.

; Get disk number.
Step2:
    mov byte [DriveNumber], dl 

; Clear the Screen.
Step3:
    mov ax, 02h
    int 010h

; Zero the variables and set the DAP size.
    mov di, VARS
    mov cx, VARS_SIZE
    xor al, al
    rep stosb
    mov byte [DAPSizeOfPacket], 0x10

; Find where the FAT and the data area are.
; There is no fixed root directory on FAT32.
Step4:
    movzx eax, WORD [ReservedSectors]
    add   eax, DWORD [HiddenSectors]
    mov   DWORD [fatstart], eax
    movzx ecx, BYTE [TotalFATs]
    imul  ecx, DWORD [SectorsPerFAT32]
    add   eax, ecx
    mov   DWORD [datasector], eax

; Step5: falls through.
; ==================================================================
; Loading BMGRAM.BIN image
; Search file in the root dir (a cluster chain) and go.
s1load_load_file_and_go:

.searchFile:
    mov eax, DWORD [RootCluster]
    mov DWORD [cluster], eax

.NEXT_DIR_CLUSTER:
    ; Load one cluster of the root dir at 0x07C0:0x0200.
    push ds
    pop  es
    mov  bx, ROOTDIR_OFFSET
    call ClusterLBA
    call ReadSectors

    ; 16 entries per sector.
    movzx cx, BYTE [SectorsPerCluster]
    shl  cx, 4
    mov  di, ROOTDIR_OFFSET
.LOOP:
    push  cx
    mov  cx, 0x000B       ; Eleven character name.
    mov  si, ImageName    ; Image name to find.
    push  di
    rep  cmpsb            ; Test for entry match.
    pop  di
    pop  cx               ; Does not change the flags.
    je  LOADFILE          ; Se o arquivo foi encontrado.
    add  di, 0x0020       ; Queue next directory entry.
    loop  .LOOP

    call NextCluster
    jb   .NEXT_DIR_CLUSTER
    jmp  FAILURE

LOADFILE:
; File's first cluster. (High and low words)
    mov eax, DWORD [di + 0x0012]  ; High word goes to the upper half.
    mov ax, WORD [di + 0x001A]
    mov DWORD [cluster], eax

setup_buffer_for_image:
; Image address (es:bx), 0:8000h.
    mov ax, IMAGE_SEGMENT
    mov es, ax
    mov bx, IMAGE_OFFSET

__loop_LOAD_IMAGE:
    call ClusterLBA       ; Convert cluster to LBA.
    call ReadSectors      ; Load one cluster, advancing es:bx.
    call NextCluster
    jb   __loop_LOAD_IMAGE

; Done:
; Pass an argument to the next stage.
; Passando o comando para o BMGRAM.BIN em 0:8000h.
Step8_PARAMETERS:
    mov dl, byte [DriveNumber]
Step9_FLY:
    PUSH WORD  IMAGE_SEGMENT  ;0       ; CS
    PUSH WORD  IMAGE_OFFSET   ;0x8000  ; Offset 
    RETF


; ======================================================
;  PARTITION TABLE 
; ======================================================
; bios = limits: h=4, c=3FF, s=A

; Colocando a partition table no lugar certo. (0x1BE).
    TIMES 446-($-$$) DB 0 

; 446  16  Partition table entry 1.
; 462  16  Partition table entry 2.
; 478  16  Partition table entry 3.
; 494  16  Partition table entry 4.
; 510  2   0xAA55. Indicates this is a valid MBR.

; Partition 0. 
P0:
.flag:      db  0x80
.startH:    db  0x01
.startC:    db  0x01
.startS:    db  0
.osType:    db  0x0C             ; FAT32 (LBA)
.endH:      db  0
.endC:      db  0
.endS:      db  0
.startLBA:       dd  0x3F        ; 63
; #todo
; We gotta send this value to the kernel.
; The file system needs to respect this limit.
.partitionSize:  dd  0x0001FFC1  ; in sectors. 131072-63

; Partition 1, 2 and 3.
P1: dd 0,0,0,0 
P2: dd 0,0,0,0 
P3: dd 0,0,0,0 

; ----------------------------------------
; Signature.
FREE_SPACE_SIZE EQU  510-($-$$)
MBR_SIG:
    TIMES FREE_SPACE_SIZE DB 0
    DW 0xAA55

;
; End
;

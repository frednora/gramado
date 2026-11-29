# src - Base source code for the display server/ compositor

The goal here is building a display server / compositor.

```
admin/  - Project administrator only.
bin/    - The place for the final binaries.
comp/   - The compositor and main event loop.
libds/  - Display server's stuff
libgdi/ - GDI
libos/  - Operating system dependent routines.
wm/     - Window Manager
```

This is the main display server for Gramado OS.

```
 * COMP00.BIN - Display Server / Compositor
 * Name: Display server.
 * Created by Fred Nora
```

```
Main parts:
+ Display server /  Compositor
+ Window manager
+ Compositor

To compose the final desktop frame there are two models:
+ Composited model
+ Non-composited mode

```

```
Files and folders for the main parts:

+ Display server:
  ds.c, ds.h, libds/

+ Window manager:
  wm.c, wm.h,

+ Compositor:
  uicomp/comp.c, uicomp/comp.h

To compose the final desktop frame there are two models:
+ Composited model
+ Non-composited mode

```


```
  COMP00 is a 'Display Server'. A display server provides a way for the applications to draw 
  in the display device, and receive input events from keyboard and mouse devices. 
  The display server needs to access the display device driver to touch 
  the real display device.

  In other words, the display server is a bridge between the 'application' and 
  the 'display device driver'.

  |Display device driver| <---- |Display server| <---- |Application|

  The client-side applications are gonna call the display server to create windows and 
  draw strings in to the screen.
```

```
  pt-br:
  O proposito de um display server e' prestar serviços para os cliente 
  atraves dos serviços oferecidos pelo driver de display device, pelo driver 
  de dispositivo teclado e pelo driver de dispositivo mouse.
  Basicamente oferece acessoa tela, ao teclado e ao mouse.
  Entao quer dizer que esse tipo de servidor nao e' propriamente um 
  servidor de janelas ... pois dar acesso a janelas e' apenas parte do serviço.
  Sendo assim, daqui pra frente meu servidor de janelas sera tratado 
  como um display server. Me parece que esse e' o termo mais usado. 
  Ou seja, Um 'desktop environment' como o gnome, utiliza um 'window system' 
  e esse window system possui um display server. 
  No Wayland o display server e' o compositor e 
  no Xorg o display server e' o X server.
```










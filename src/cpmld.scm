; CPMLD.SCM - CP/M wrapper loader front-end (roadmap 54).
; Run: r tscm / g 4000 CPMLD.SCM
; One run installs the wrapper (CPMWRAP: BDOS/BIOS
; translation layer + loader), loads the guest
; (default CPMGST) at 0x0100, runs it, and returns to
; the shell on warm boot.  Edit the guest name below
; to run another CP/M program from the current drive.
(display "CPMLD: starting CP/M session")
(newline)
(exec-program "CPMWRAP" "CPMGST")
(display "CPMLD: back in TOS")
(newline)

; SOSLD.SCM - S-OS wrapper loader front-end (roadmap 51).
; Run: r tscm / g 4000 SOSLD.SCM
; One run installs the wrapper (SOSWRAP: SOSCRN screen/key
; calls + SOSFIL file calls co-resident), loads the guest
; (default SOSGST) through the S-OS calls, runs it, and
; returns to the shell.  Edit the guest name below to run
; another S-OS program from the current drive.
(display "SOSLD: starting S-OS session")
(newline)
(exec-program "SOSWRAP" "SOSGST")
(display "SOSLD: back in TOS")
(newline)

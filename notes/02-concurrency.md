# Notes: concurrency with fork and select

- **argc/argv:** `argv[0]` is the program name. The server takes 2 ports
  (`argc == 3`) and the client takes a port and an IP (`argc == 3`).
- **Why does a single-process server not scale?** It blocks in a loop on one
  client and stops listening to new ones.
- **`fork()`:** returns the child's PID in the parent and 0 in the child. The
  child gets copies of all descriptors, so each side closes the ones it
  doesn't use.
- **One socket, one port.** You can't bind two ports to one socket.
- **Two sockets with blocking `accept()`:** whichever you call first blocks the
  other.
- **`select()` with all three `fd_set`s NULL and a 5 s timeout:** just a
  5-second sleep.
- **`select()` loop:**
    - Declare the `fd_set` outside the loop, but call `FD_ZERO` and `FD_SET` inside
      it, because `select` modifies the set.
    - Pass a NULL timeout to block like `accept()` did.
    - Use `FD_ISSET` to see which socket is ready.
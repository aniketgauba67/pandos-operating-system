# Pandos / uMPS3 Operating System

Educational operating system kernel implementation for the CS372 Pandos project, built for the uMPS3 MIPS simulator. The repository is organized by project phase and grows from core kernel data structures into process management, exception handling, virtual memory, support-level services, device I/O, DMA-style block operations, and a delay facility.

This project is intentionally low-level: it avoids a hosted C runtime, targets MIPS I with the uMPS3 toolchain, and uses memory-mapped hardware registers, BIOS-provided exception state, kernel semaphores, pass-up vectors, and explicit process control blocks.

## Key Features

| Area | Implementation Summary |
| --- | --- |
| Kernel data structures | Static PCB pool, process queues, parent/child process trees, and Active Semaphore List (ASL). |
| Process management | Kernel process creation, recursive termination, CPU-time accounting, semaphore blocking, and support-structure association. |
| Scheduling | FIFO ready queue with processor-local timer preemption and idle/deadlock handling. |
| Exception handling | Central exception dispatcher, syscall validation, program traps, TLB exception routing, and "pass up or die" support-level policy. |
| Interrupt handling | Processor local timer, interval timer, and device interrupt handling for disk, flash, printer, terminal, and pseudo-clock events. |
| Virtual memory | Per-process page tables, ASIDs, TLB refill, swap pool metadata, page fault pager, and round-robin frame selection. |
| Support-level services | U-proc setup, support contexts, terminal/printer syscalls, time-of-day syscall, and controlled user-process termination. |
| Device I/O | Synchronized terminal and printer I/O through memory-mapped device registers and WAITIO. |
| DMA block I/O | Phase 4 disk/flash support with DMA buffers, disk geometry translation, protected backing-store regions, and SYS14-SYS17 wrappers. |
| Delay facility | Phase 5 delay daemon, Active Delay List, private semaphores, and SYS18 delay handling. |

## System Architecture

The implementation follows the Pandos layered model:

1. **Phase 1 - Kernel Data Structures**
   - Implements process control blocks (`pcb.c`) and the Active Semaphore List (`asl.c`).
   - Provides the reusable queue, tree, and blocking primitives used by later phases.

2. **Phase 2 - Nucleus**
   - Adds kernel initialization, scheduling, interrupts, exceptions, process syscalls, and device wait support.
   - Initializes the pass-up vector, PCB/ASL pools, device semaphores, interval timer, and first process.

3. **Phase 3 - Virtual Memory and Support Level**
   - Adds U-proc initialization, support structures, page tables, TLB refill handling, pager logic, and support-level syscalls.
   - Includes tester programs for terminals, printers, CPU/user workloads, and paging stress scenarios.

4. **Phase 4 - DMA Device Support**
   - Adds disk and flash I/O support in `deviceSupportDMA.c`.
   - Provides `diskPut`, `diskGet`, `flashPut`, and `flashGet` wrappers and backing-store disk operations.

5. **Phase 5 - Delay Facility**
   - Adds a kernel delay daemon and delay syscall support.
   - Tracks sleeping processes in a sorted Active Delay List and wakes them using clock ticks.

## Major Components

| Path | Purpose |
| --- | --- |
| `pandos/h/` | Shared constants, types, structs, syscall codes, macros, and module interfaces. |
| `pandos/phase1/pcb.c` | PCB allocation, process queues, and process tree operations. |
| `pandos/phase1/asl.c` | Active Semaphore List implementation for blocked process queues. |
| `pandos/phase2/initial.c` | Kernel bootstrap, pass-up vector setup, first process creation. |
| `pandos/phase2/scheduler.c` | FIFO scheduler, timer setup, wait/halt/panic cases. |
| `pandos/phase2/exceptions.c` | Kernel syscall handling, process control, semaphore operations, pass-up policy. |
| `pandos/phase2/interrupts.c` | Timer, pseudo-clock, and external device interrupt handling. |
| `pandos/phase3/initProc.c` | U-proc creation, support structures, page tables, exception contexts. |
| `pandos/phase3/vmSupport.c` | Swap pool, TLB refill handler, and pager. |
| `pandos/phase3/sysSupport.c` | Support-level syscall dispatcher and terminal/printer I/O. |
| `pandos/phase4/deviceSupportDMA.c` | Disk/flash DMA buffer support and SYS14-SYS17 device services. |
| `pandos/phase5/delayDaemon.c` | Delay daemon, delay descriptors, Active Delay List, and SYS18 handling. |
| `pandos/phase*/testers/` | uMPS3 user-process test programs and generated device images. |

## Technologies Used

- C for freestanding kernel and user-process code.
- MIPS I / o32 ABI target flags.
- uMPS3 simulator and support tools.
- `mipsel-linux-gnu-gcc`, `mipsel-linux-gnu-ld`, and `mipsel-linux-gnu-as`.
- uMPS3 conversion/device utilities: `umps3-elf2umps` and `umps3-mkdev`.
- Pandos kernel interfaces: `libumps`, BIOS data page, pass-up vector, processor state, and device register area.

## Repository Structure

```text
.
|-- README.md
|-- LICENSE
`-- pandos
    |-- h
    |   |-- const.h
    |   |-- types.h
    |   |-- pcb.h
    |   |-- asl.h
    |   |-- initial.h
    |   |-- scheduler.h
    |   |-- exceptions.h
    |   |-- interrupts.h
    |   |-- initProc.h
    |   |-- vmSupport.h
    |   |-- sysSupport.h
    |   |-- deviceSupportDMA.h
    |   `-- delayDaemon.h
    |-- phase1
    |-- phase2
    |-- phase3
    |   `-- testers
    |-- phase4
    |   `-- testers
    `-- phase5
        `-- testers
```

Each phase is self-contained enough to build its corresponding kernel artifact, while reusing headers from `pandos/h`.

## Build Instructions

Install uMPS3 and a MIPS little-endian cross toolchain before building. The Makefiles automatically look for uMPS3 under `/usr` first and then `/usr/local`.

Build a kernel phase:

```sh
cd pandos/phase5
make
```

This produces a `kernel.core.umps` image for uMPS3. Earlier phases can be built the same way:

```sh
cd pandos/phase1 && make
cd ../phase2 && make
cd ../phase3 && make
cd ../phase4 && make
cd ../phase5 && make
```

Clean generated artifacts within a phase:

```sh
make clean
```

Use `make distclean` in the phase directories that define it when you also want to remove additional uMPS3 kernel/device outputs.

## Run Instructions

The repository contains uMPS3 kernel images and terminal device images for later phases, including `term0.umps` through `term7.umps` in phases 4 and 5. A typical workflow is:

1. Build the target phase with `make`.
2. Open uMPS3.
3. Create or load a machine configuration.
4. Attach the generated `kernel.core.umps` as the kernel core image.
5. Attach the relevant terminal, flash, or disk `.umps` files for the phase/test being run.
6. Start the simulator and inspect terminal/printer output.

The exact uMPS3 configuration depends on the course-provided machine setup and the specific phase being evaluated.

## Testing Instructions

The repository includes both kernel phase tests and support-level/user-process tests.

Build phase 3 user-process tests:

```sh
cd pandos/phase3/testers/testers
make
```

Build phase 4 disk/flash tests and disk images:

```sh
cd pandos/phase4/testers
make
```

Build phase 5 delay tests:

```sh
cd pandos/phase5/testers
make
```

Representative tests include:

| Phase | Test Coverage |
| --- | --- |
| Phase 1 | PCB and ASL behavior via `p1test.c`. |
| Phase 2 | Nucleus behavior via `p2test.c`. |
| Phase 3 | Terminal I/O, printer I/O, time-of-day, sorting/string workloads, Fibonacci tests, and swap stress tests. |
| Phase 4 | Flash and disk I/O tests, including generated disk images. |
| Phase 5 | Delay syscall behavior and time-of-day validation. |

## Important Implementation Details

- **Static allocation:** Core kernel structures use fixed-size static pools such as `MAXPROC`, `UPROCMAX`, and `SWAPPOOL_SIZE`, which is appropriate for the Pandos educational kernel environment.
- **Ready queue:** Processes are scheduled from a FIFO circular doubly linked ready queue, with timer preemption using the processor local timer.
- **Process hierarchy:** Kernel termination recursively removes a process and its children, including blocked children on semaphores or device queues.
- **Device semaphores:** Device I/O uses semaphores indexed by interrupt line and device number. Terminals are handled specially because transmit and receive are separate sub-devices.
- **Exception flow:** The nucleus handles SYS1-SYS8 and passes support-level work to per-process support contexts when possible.
- **Virtual memory:** U-procs receive private page tables with 32 entries. The TLB refill handler writes entries from the active process page table, while the pager resolves invalid TLB faults by loading pages into the swap pool.
- **Swap pool:** Frames are selected in round-robin order. When a frame is occupied, the old page table entry is invalidated, the TLB is cleared, and the old page is written back.
- **Phase 4 DMA support:** Disk and flash operations copy data through reserved DMA buffers, synchronize per device, validate user access, and protect reserved backing-store regions.
- **Delay service:** SYS18 inserts a process into a sorted Active Delay List. A daemon wakes delayed processes on clock ticks by signaling their private semaphores.

## Known Limitations

- The code is designed for uMPS3 and the Pandos course environment, not as a general-purpose operating system.
- Process, semaphore, U-proc, and swap-pool counts are fixed by compile-time constants.
- Run behavior depends on correct uMPS3 device attachment and course-provided simulator configuration.
- Phase directories represent incremental project milestones. Some functionality appears in a specific phase rather than being uniformly compiled into every later directory.
- Several generated `.umps` artifacts are present in the repository; rebuilding them requires the uMPS3 toolchain.

## What I Learned

- How operating systems represent processes using PCBs, queues, process trees, and saved processor states.
- How schedulers interact with timers, interrupts, process accounting, and blocking primitives.
- How exception dispatch works at the boundary between kernel mode, support level, and user processes.
- How virtual memory uses page tables, ASIDs, TLB refill, page fault handling, swap metadata, and backing-store I/O.
- How memory-mapped device registers, interrupts, and semaphores combine to implement synchronous device operations.
- How to reason carefully about low-level invariants in a freestanding C environment without standard library conveniences.

## Academic Integrity

This repository represents coursework for an operating systems project. It is shared for portfolio and review purposes. Future students should follow their course collaboration and academic integrity policies and should not submit this code as their own work.

## Author

Aniket Gauba

Selected source headers also credit Daniel Chu as a project collaborator on later phase modules.

## License

This project is licensed under the MIT License. See [LICENSE](LICENSE) for details.

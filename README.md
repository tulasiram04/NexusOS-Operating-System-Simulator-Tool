# 🖥️ NexusOS: A Complete Multi-threaded Operating System Simulator

[![C++ Version](https://img.shields.io/badge/C%2B%2B-17%2F20-blue.svg)](https://en.cppreference.com/w/cpp/17)
[![React Version](https://img.shields.io/badge/React-19-cyan.svg)](https://react.dev/)
[![Electron Version](https://img.shields.io/badge/Electron-43-violet.svg)](https://www.electronjs.org/)
[![License](https://img.shields.io/badge/License-MIT-green.svg)](LICENSE)

NexusOS is an enterprise-grade, multi-threaded operating system simulation engine and live performance control center. It represents a full-stack systems engineering solution, blending a low-level C++ simulation kernel with a retro-styled Windows Classic/XP desktop UI built using React, TypeScript, and Electron.

Instead of outputting simple dry terminal logs, NexusOS simulates and visualizes core computer science concepts—CPU scheduling queues, virtual paging table frame grids, Banker's resource matrices, deadlock Resource Allocation Graphs (RAG), and a sector-based Virtual File System (VFS)—in real-time.

---

## 🏛️ System Architecture

NexusOS is designed with strict separation of concerns, decoupling the high-performance simulation engine from the rendering layer via an event-driven Inter-Process Communication (IPC) bridge.

```mermaid
graph TD
    %% Frontend Subsystem
    subgraph Frontend [React-Electron Desktop Dashboard]
        UI[Windows Classic Desktop UI]
        State[React State / Context Store]
        Bridge[IPC Channel Renderer]
        UI <--> State
        State <--> Bridge
    end

    %% IPC Bridge
    subgraph IPC [Inter-Process Communication]
        MainIPC[Electron Main Process IPC Bridge]
        StdinOut[Standard Input/Output Pipeline]
        Bridge <-->|IPC Events| MainIPC
        MainIPC <-->|Stdin/Stdout JSON Streams| StdinOut
    end

    %% Backend Subsystem
    subgraph Backend [C++17 Simulator Kernel Engine]
        Kernel[Kernel Coordinator]
        Logger[Thread-Safe Asynchronous Logger]
        ProcMan[Process Control Blocks PCB & Manager]
        Sched[CPU Scheduler Strategy Pattern]
        MemMan[RAM Page Tables & Allocators]
        Deadlock[RAG DFS Scan & Banker's Safety]
        VFS[Inode Virtual File System]
        Monitor[Console Top System Monitor]

        StdinOut <-->|Command Exec / Telemetry JSON| Kernel
        Kernel <--> Logger
        Kernel <--> ProcMan
        Kernel <--> Sched
        Kernel <--> MemMan
        Kernel <--> Deadlock
        Kernel <--> VFS
        Kernel <--> Monitor
    end
    
    classDef frontend fill:#d4ecff,stroke:#337ab7,stroke-width:2px;
    classDef backend fill:#e2ffe2,stroke:#5cb85c,stroke-width:2px;
    classDef ipc fill:#fff4d4,stroke:#f0ad4e,stroke-width:2px;
    
    class UI,State,Bridge frontend;
    class Kernel,Logger,ProcMan,Sched,MemMan,Deadlock,VFS,Monitor backend;
    class MainIPC,StdinOut ipc;
```

### 1. The C++17 Simulator Engine
The core execution engine is compiled with standard C++17/20 threads, mutexes, condition variables, and custom smart pointers.
*   **Asynchronous Logger:** A lock-free/mutex-guarded ring buffer utilizing condition variables and a background worker thread. It flushes raw system traces into binary files, which can be dynamically decoded.
*   **System Ticker:** Runs a continuous simulation cycle (default tick rate of 150ms), dispatching ticks to memory, process scheduling, and deadlock prevention systems.

### 2. The React/Electron Frontend
A nostalgic 90s-style desktop workspace that brings native desktop window affordances to the simulator.
*   **Draggable Panels:** Realized using custom delta-coordinate splitters and mouse-drag event listeners.
*   **SVG Rendering Engines:** Dynamically draws CPU workloads, memory histories, process timelines, and lock graphs based on real-time telemetry updates.

---

## ⚙️ Core Subsystems in Detail

### 1. CPU Scheduling Engine
Simulates CPU task execution using a flexible Strategy Pattern that allows on-the-fly algorithm swapping:
*   **First-Come, First-Served (FCFS):** Non-preemptive queue processing.
*   **Shortest Remaining Time First (SRTF/SJF):** Preemptive scheduling based on shortest estimated burst time.
*   **Round Robin (RR):** Preemptive scheduler cycling threads at fixed time-quantum steps.
*   **Priority Scheduling:** Prioritized job execution.
*   **Multilevel Feedback Queues (MLFQ):** Multi-priority queue feedback system with aging parameters to prevent starvation.

### 2. RAM Memory & Paging Manager
Models a simulated 4096 KB physical RAM layout and maps logical addresses using page tables:
*   **Partition Allocators:** Implements First-Fit, Best-Fit, Worst-Fit, and Buddy System allocation schemes.
*   **Paging & Segment Descriptors:** Configures page tables for Stack, Heap, Code, and Data segments.
*   **Page Replacement Algorithmic Schemes:** Simulates FIFO, Least Recently Used (LRU), and Optimal replacement patterns, outputting Translation Lookaside Buffer (TLB) hit/miss ratios.

### 3. Deadlock Prevention & Recovery
Provides live safety assessments and resolves lock conflicts:
*   **Banker's Algorithm:** Validates maximum resource requests against available pools, computing safety states on every tick.
*   **Resource Allocation Graphs (RAG):** Constructs nodes and edges reflecting resource holds and claims.
*   **Cycle Detection DFS:** Runs depth-first searches across the RAG to identify circular wait states.
*   **Recovery Handler:** Auto-preempts process victims to break deadlock cycles.

### 4. Virtual File System (VFS)
A fully simulated inode-based filesystem that acts on a single binary virtual disk:
*   **Virtual Disk (`data/disk.bin`):** Formats blocks and allocates files linearly or using a custom FAT-like system.
*   **Inode Tree Compilation:** Serializes and deserializes the entire directory structure.
*   **Color-Coded Allocation Grid:** Renders a sector block visualizer in the terminal/GUI indicating sectors claimed by active files.

---

## 📂 Project Directory Structure

```text
NexusOS/
├── CMakeLists.txt                 # CMake project file for C++ target compilation
├── main.cpp                       # System entry point and CLI runner
├── build.bat                      # Windows build script wrapper
├── resource.rc                    # Windows native executable icon resource configuration
├── app_icon.ico                   # NexusOS retro branding desktop icon
├── Project_Documentation.html     # HTML detailed systems description
├── about_nexusos.html             # HTML introduction page
├── include/nexus_os/              # C++ Header Files
│   ├── core/                      # Kernel, boot configs, thread-safe logger, types
│   ├── scheduler/                 # Strategy schedulers (FCFS, RR, MLFQ, etc.)
│   ├── memory/                    # Allocators (Buddy, First-Fit), TLB, page replacement
│   ├── deadlock/                  # Resource Allocation Graph & Banker's checks
│   ├── filesystem/                # Inodes, block mapping, and directory systems
│   ├── resource/                  # Mutex, Semaphore, and hardware lock simulations
│   ├── shell/                     # Command parser and terminal command interfaces
│   ├── monitor/                   # Real-time console top dashboard renderer
│   └── utils/                     # Color maps, date, and math helpers
├── src/                           # C++ Source Files
│   ├── core/, deadlock/, memory/, filesystem/, etc. # Subsystem implementations
└── web/                           # Electron Frontend Code
    ├── package.json               # Frontend dependencies & npm script configurations
    ├── vite.config.ts             # Vite packaging bundle configs
    ├── electron-main.cjs          # Electron background process orchestrator
    ├── preload.cjs                # Electron sandbox bridge script
    └── src/                       # React 19 Components, hooks, and views
```

---

## 🛠️ Build and Installation

### 1. Build C++ Kernel Engine Standalone
Ensure you have a C++17 compliant compiler (MSVC 2017+, GCC 8+, or Clang 7+) and CMake 3.15+ installed.

```bash
# Configure build output
cmake -B build -S .

# Build the project
cmake --build build --config Release
```
Run the executable:
*   **Windows:** `.\build\Release\NexusOS.exe`
*   **Linux/macOS:** `./build/NexusOS`

### 2. Run the Electron Frontend Dashboard
Ensure you have Node.js 18+ and npm installed.

```bash
# Navigate to web directory
cd web

# Install dependencies
npm install

# Run hot-reloading development server
npm run dev
```

---

## 🎮 Command Guide & Verification

When starting the C++ Kernel simulator, log in with:
*   **Username:** `admin`
*   **Password:** `admin`

You can run the following interactive commands directly in the shell:

| Command | Action |
|---|---|
| `monitor` | Launches the top-style dashboard (press `q` to return). |
| `scheduler <FCFS\|SJF\|RR\|PRIORITY\|MLQ\|MLFQ>` | Changes the active CPU scheduling strategy. |
| `cpu` | Displays Gantt charts and average waiting times. |
| `memory` | Prints physical frame tables, segment details, and TLB stats. |
| `deadlock` | Prints Resource Allocation Graphs (RAG) and runs Banker's validation checks. |
| `disk` | Prints the color-coded sectors of the Virtual File System. |
| `create <pid> <name> <burst> <priority> <ram_kb>` | Spawns a custom simulated process. |
| `kill <pid>` | Terminates a running process. |
| `ls`, `mkdir <dir>`, `touch <file>`, `rm <file>` | Navigates and modifies the VFS. |

---

## 📜 License
This project is licensed under the MIT License - see the LICENSE file for details.

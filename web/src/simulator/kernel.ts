export interface Process {
  pid: number;
  name: string;
  state: 'RUNNING' | 'READY' | 'WAITING' | 'BLOCKED' | 'TERMINATED';
  priority: number;
  burst: number;
  burstLeft: number;
  memory: number; // in KB
  wait: number;
  exec: number;
  resp: number;
  arrivalTime: number;
  completionTime?: number;
  waitReason?: string;
}

export interface MemoryBlock {
  startAddr: number;
  size: number;
  pid: number; // -1 if free
  allocated: boolean;
}

export interface ResourceAllocation {
  cpuCore: string;
  printer: string;
  disk: string;
  network: string;
  scanner: string;
}

export interface LogLine {
  timeStr: string;
  module: string;
  message: string;
  severity: 'INFO' | 'WARNING' | 'ERROR';
}

// Virtual File System Node
export interface FSNode {
  name: string;
  type: 'file' | 'dir';
  content?: string;
  children?: { [key: string]: FSNode };
}

export interface SimulatorState {
  processes: Process[];
  memoryMap: MemoryBlock[];
  resources: ResourceAllocation;
  logs: LogLine[];
  systemTick: number;
  uptimeSeconds: number;
  activePid: number | null;
  notifications: {
    processCreated: boolean;
    memoryAllocated: boolean;
    contextSwitch: boolean;
    tick: number;
    allServicesNormal: boolean;
  };
  schedulerInfo: {
    algorithm: string;
    quantum: number;
    totalSwitches: number;
    avgWaitTime: number;
    cpuUtilization: number;
  };
  runningHistory: { cpu: number[]; memory: number[] };
  shellCwd: string; // Current Shell Working Directory path
  shellTheme: 'classic' | 'dark' | 'matrix' | 'custom';
}

export class NexusKernel {
  private state: SimulatorState;
  private nextPid: number = 100;
  private commandHistory: string[] = [];

  // VFS state
  private rootDir: FSNode;
  private cwdPath: string[] = ['home', 'admin']; // starts in /home/admin

  constructor() {
    // Scaffold initial VFS
    this.rootDir = {
      name: '/',
      type: 'dir',
      children: {
        'bin': {
          name: 'bin',
          type: 'dir',
          children: {
            'nexus': { name: 'nexus', type: 'file', content: 'NexusOS Core Kernel Simulator v2.0.0' }
          }
        },
        'home': {
          name: 'home',
          type: 'dir',
          children: {
            'admin': {
              name: 'admin',
              type: 'dir',
              children: {
                'readme.txt': {
                  name: 'readme.txt',
                  type: 'file',
                  content: 'Welcome to NexusOS Control Center!\nRun simulation commands like: create chrome 2 10 512\nThen: run 20\nType help to see all 22 commands.'
                }
              }
            }
          }
        },
        'logs': {
          name: 'logs',
          type: 'dir',
          children: {
            'boot.log': { name: 'boot.log', type: 'file', content: 'Kernel initialized.\nMemory Manager loaded.\nScheduler started.' }
          }
        }
      }
    };

    this.state = {
      processes: [],
      memoryMap: [{ startAddr: 0, size: 4096, pid: -1, allocated: false }],
      resources: {
        cpuCore: 'Idle',
        printer: 'Idle',
        disk: 'Idle',
        network: 'Idle',
        scanner: 'Idle',
      },
      logs: [],
      systemTick: 0,
      uptimeSeconds: 0,
      activePid: null,
      notifications: {
        processCreated: false,
        memoryAllocated: false,
        contextSwitch: false,
        tick: 0,
        allServicesNormal: true,
      },
      schedulerInfo: {
        algorithm: 'Round Robin',
        quantum: 2,
        totalSwitches: 0,
        avgWaitTime: 0,
        cpuUtilization: 0,
      },
      runningHistory: {
        cpu: Array(50).fill(0).map(() => 40 + Math.floor(Math.random() * 30)),
        memory: Array(50).fill(0).map(() => 15 + Math.floor(Math.random() * 5)),
      },
      shellCwd: '/home/admin',
      shellTheme: 'classic',
    };

    this.log('Kernel', 'NexusOS booted successfully', 'INFO');
    this.log('Security', 'User admin logged in (Kernel Mode)', 'INFO');
  }

  public getState(): SimulatorState {
    return JSON.parse(JSON.stringify(this.state));
  }

  public getCommandHistory(): string[] {
    return [...this.commandHistory];
  }

  public addToHistory(line: string): void {
    const trimmed = line.trim();
    if (!trimmed) return;
    this.commandHistory.push(trimmed);
    if (this.commandHistory.length > 50) this.commandHistory.shift();
  }

  private getFormattedTime(): string {
    const totalSecs = this.state.uptimeSeconds;
    const hh = Math.floor(totalSecs / 3600).toString().padStart(2, '0');
    const mm = Math.floor((totalSecs % 3600) / 60).toString().padStart(2, '0');
    const ss = (totalSecs % 60).toString().padStart(2, '0');
    return `${hh}:${mm}:${ss}`;
  }

  public log(module: string, message: string, severity: 'INFO' | 'WARNING' | 'ERROR') {
    const timeStr = this.getFormattedTime();
    this.state.logs.push({ timeStr, module, message, severity });
    if (this.state.logs.length > 50) {
      this.state.logs.shift();
    }
  }

  // VFS Traverser Helper
  private getNodeAtPath(pathSegments: string[]): FSNode | null {
    let current: FSNode = this.rootDir;
    for (const segment of pathSegments) {
      if (!current.children || !current.children[segment]) {
        return null;
      }
      current = current.children[segment];
    }
    return current;
  }

  private resolvePath(targetPath: string): string[] | null {
    if (!targetPath) return [...this.cwdPath];
    const segments = targetPath.startsWith('/')
      ? targetPath.split('/').filter(Boolean)
      : [...this.cwdPath, ...targetPath.split('/').filter(Boolean)];
    
    // Resolve relative traversal (e.g. '.' or '..')
    const resolved: string[] = [];
    for (const seg of segments) {
      if (seg === '.') continue;
      if (seg === '..') {
        resolved.pop();
      } else {
        resolved.push(seg);
      }
    }
    // Verify path exists
    const node = this.getNodeAtPath(resolved);
    return node ? resolved : null;
  }

  // First Fit memory allocation
  private allocateMemory(pid: number, size: number): boolean {
    for (let i = 0; i < this.state.memoryMap.length; ++i) {
      const block = this.state.memoryMap[i];
      if (!block.allocated && block.size >= size) {
        if (block.size > size) {
          const newBlock: MemoryBlock = {
            startAddr: block.startAddr + size,
            size: block.size - size,
            pid: -1,
            allocated: false,
          };
          this.state.memoryMap.splice(i + 1, 0, newBlock);
        }
        block.size = size;
        block.pid = pid;
        block.allocated = true;
        this.log('Memory', `Allocated ${size} KB to PID ${pid}`, 'INFO');
        this.state.notifications.memoryAllocated = true;
        return true;
      }
    }
    this.log('Memory', `Allocation failed for ${size} KB (PID ${pid}): Out of memory`, 'ERROR');
    return false;
  }

  private deallocateMemory(pid: number) {
    for (let i = 0; i < this.state.memoryMap.length; ++i) {
      const block = this.state.memoryMap[i];
      if (block.pid === pid) {
        block.pid = -1;
        block.allocated = false;
        this.log('Memory', `Deallocated RAM block of PID ${pid}`, 'INFO');
      }
    }
    this.mergeFreeMemoryBlocks();
  }

  private mergeFreeMemoryBlocks() {
    for (let i = 0; i < this.state.memoryMap.length - 1; ++i) {
      const current = this.state.memoryMap[i];
      const next = this.state.memoryMap[i + 1];
      if (!current.allocated && !next.allocated) {
        current.size += next.size;
        this.state.memoryMap.splice(i + 1, 1);
        i--;
      }
    }
  }

  public createProcess(name: string, priority: number, burst: number, memory: number): string {
    const pid = this.nextPid++;
    if (!this.allocateMemory(pid, memory)) {
      return `Error: Failed to allocate ${memory} KB memory for process '${name}'.`;
    }

    const newProc: Process = {
      pid,
      name,
      state: 'READY',
      priority,
      burst,
      burstLeft: burst,
      memory,
      wait: 0,
      exec: 0,
      resp: 0,
      arrivalTime: this.state.systemTick,
    };

    this.state.processes.push(newProc);
    this.state.notifications.processCreated = true;
    this.log('Process', `Created process ${name} (PID: ${pid})`, 'INFO');
    this.log('Scheduler', `Added PID ${pid} to Ready Queue`, 'INFO');

    const lowerName = name.toLowerCase();
    if (lowerName.includes('chrome') || lowerName.includes('browser')) {
      this.state.resources.network = `${name} (PID: ${pid})`;
    } else if (lowerName.includes('vscode') || lowerName.includes('editor')) {
      this.state.resources.printer = `${name} (PID: ${pid})`;
    } else if (lowerName.includes('spotify') || lowerName.includes('music')) {
      this.state.resources.disk = `${name} (PID: ${pid})`;
    } else if (lowerName.includes('db') || lowerName.includes('database')) {
      this.state.resources.disk = `${name} (PID: ${pid})`;
      newProc.state = 'WAITING';
      newProc.waitReason = 'I/O Wait';
    } else if (lowerName.includes('terminal')) {
      this.state.resources.scanner = `${name} (PID: ${pid})`;
    }

    this.recalculateAverages();
    return `Process '${name}' created successfully with PID ${pid}.`;
  }

  public tick() {
    this.state.systemTick++;
    this.state.uptimeSeconds++;
    this.state.notifications.tick = this.state.systemTick;

    const activeProcs = this.state.processes.filter(p => p.state !== 'TERMINATED');
    let running = activeProcs.find(p => p.state === 'RUNNING');
    const readyQueue = activeProcs.filter(p => p.state === 'READY');
    const waitingQueue = activeProcs.filter(p => p.state === 'WAITING');

    for (const rp of readyQueue) {
      rp.wait++;
    }

    let needsContextSwitch = false;

    if (running) {
      running.burstLeft--;
      running.exec++;
      if (running.exec === 1) {
        running.resp = running.wait;
      }

      if (running.burstLeft <= 0) {
        running.state = 'TERMINATED';
        running.completionTime = this.state.systemTick;
        this.deallocateMemory(running.pid);
        this.log('Process', `Process ${running.name} (PID: ${running.pid}) finished execution`, 'INFO');
        this.releaseResourcesForPid(running.pid);
        this.state.activePid = null;
        running = undefined;
        needsContextSwitch = true;
      } else if (this.state.schedulerInfo.algorithm === 'Round Robin' && running.exec % this.state.schedulerInfo.quantum === 0) {
        running.state = 'READY';
        this.log('Scheduler', `Quantum expired for process ${running.name} (PID: ${running.pid})`, 'INFO');
        needsContextSwitch = true;
      }
    } else {
      needsContextSwitch = true;
    }

    if (needsContextSwitch) {
      let nextProc: Process | undefined;
      if (this.state.schedulerInfo.algorithm === 'Priority Scheduling') {
        const sortedReady = [...readyQueue].sort((a, b) => a.priority - b.priority);
        nextProc = sortedReady[0];
      } else {
        nextProc = readyQueue[0];
      }

      const oldPidName = running ? `${running.name} (PID: ${running.pid})` : 'None';
      if (nextProc) {
        nextProc.state = 'RUNNING';
        this.state.activePid = nextProc.pid;
        this.state.resources.cpuCore = `${nextProc.name} (PID: ${nextProc.pid})`;
        this.state.schedulerInfo.totalSwitches++;
        this.state.notifications.contextSwitch = true;
        this.log('Scheduler', `Context Switch: ${oldPidName} -> ${nextProc.name} (PID: ${nextProc.pid})`, 'INFO');
        
        if (running && running.state === 'READY') {
          const idx = this.state.processes.findIndex(p => p.pid === running!.pid);
          if (idx !== -1) {
            this.state.processes.splice(idx, 1);
            this.state.processes.push(running);
          }
        }
      } else {
        this.state.activePid = null;
        this.state.resources.cpuCore = 'Idle';
        if (running) {
          this.log('Scheduler', `Context Switch: ${oldPidName} -> Idle`, 'INFO');
        }
      }
    }

    for (const wp of waitingQueue) {
      wp.wait++;
      if (Math.random() < 0.15) {
        wp.state = 'READY';
        this.log('Scheduler', `I/O Complete: Moved ${wp.name} (PID: ${wp.pid}) to Ready Queue`, 'INFO');
      }
    }

    let cpuUsagePct = 0;
    const runningProc = this.state.processes.find(p => p.state === 'RUNNING');
    if (runningProc) {
      cpuUsagePct = 30 + Math.floor(Math.random() * 40);
    } else {
      cpuUsagePct = 5 + Math.floor(Math.random() * 10);
    }
    
    let usedRAM = this.state.memoryMap.filter(m => m.allocated).reduce((acc, m) => acc + m.size, 0);
    let memUsagePct = Math.round((usedRAM * 100) / 4096);

    this.state.runningHistory.cpu.push(cpuUsagePct);
    if (this.state.runningHistory.cpu.length > 50) this.state.runningHistory.cpu.shift();

    this.state.runningHistory.memory.push(memUsagePct);
    if (this.state.runningHistory.memory.length > 50) this.state.runningHistory.memory.shift();

    this.state.schedulerInfo.cpuUtilization = cpuUsagePct;
    this.recalculateAverages();
  }

  private releaseResourcesForPid(pid: number) {
    const format = `(PID: ${pid})`;
    if (this.state.resources.cpuCore.includes(format)) this.state.resources.cpuCore = 'Idle';
    if (this.state.resources.printer.includes(format)) this.state.resources.printer = 'Idle';
    if (this.state.resources.disk.includes(format)) this.state.resources.disk = 'Idle';
    if (this.state.resources.network.includes(format)) this.state.resources.network = 'Idle';
    if (this.state.resources.scanner.includes(format)) this.state.resources.scanner = 'Idle';
  }

  private recalculateAverages() {
    const activeProcs = this.state.processes.filter(p => p.state !== 'TERMINATED');
    if (activeProcs.length === 0) {
      this.state.schedulerInfo.avgWaitTime = 0;
      return;
    }
    const totalWait = activeProcs.reduce((acc, p) => acc + p.wait, 0);
    this.state.schedulerInfo.avgWaitTime = parseFloat((totalWait / activeProcs.length).toFixed(2));
  }

  // Banker's Algorithm Deadlock Analyzer
  private runBankersCheck(): { safe: boolean; path: number[] } {
    const active = this.state.processes.filter(p => p.state !== 'TERMINATED');
    if (active.length === 0) return { safe: true, path: [] };

    // Simulate 3 resource types: A (CPU Core), B (Printer), C (Disk)
    const n = active.length;
    const m = 3;

    // Available resources
    const avail = [1, 1, 1]; // standard unit devices
    // adjust available depending on what's active
    if (this.state.resources.cpuCore !== 'Idle') avail[0] = 0;
    if (this.state.resources.printer !== 'Idle') avail[1] = 0;
    if (this.state.resources.disk !== 'Idle') avail[2] = 0;

    const allocation = active.map(p => {
      const alloc = [0, 0, 0];
      const pidStr = `(PID: ${p.pid})`;
      if (this.state.resources.cpuCore.includes(pidStr)) alloc[0] = 1;
      if (this.state.resources.printer.includes(pidStr)) alloc[1] = 1;
      if (this.state.resources.disk.includes(pidStr)) alloc[2] = 1;
      return alloc;
    });

    const maxNeed = active.map((p, idx) => {
      // Max demands are allocated + some random requirements
      const alloc = allocation[idx];
      return [
        alloc[0] + (p.priority > 1 ? 1 : 0),
        alloc[1] + (p.pid % 2 === 0 ? 1 : 0),
        alloc[2] + (p.burstLeft > 5 ? 1 : 0),
      ];
    });

    const need = active.map((_, i) => {
      return [
        maxNeed[i][0] - allocation[i][0],
        maxNeed[i][1] - allocation[i][1],
        maxNeed[i][2] - allocation[i][2],
      ];
    });

    const finish = Array(n).fill(false);
    const safeSeq: number[] = [];
    const work = [...avail];

    let count = 0;
    while (count < n) {
      let found = false;
      for (let i = 0; i < n; i++) {
        if (!finish[i]) {
          let j;
          for (j = 0; j < m; j++) {
            if (need[i][j] > work[j]) break;
          }

          if (j === m) {
            for (let k = 0; k < m; k++) {
              work[k] += allocation[i][k];
            }
            safeSeq.push(active[i].pid);
            finish[i] = true;
            found = true;
            count++;
          }
        }
      }

      if (!found) {
        return { safe: false, path: [] };
      }
    }

    return { safe: true, path: safeSeq };
  }

  // Shell Command Controller
  public executeCommand(line: string, logToHistory: boolean = false): string[] {
    const tokens = line.trim().split(/\s+/);
    const cmd = tokens[0].toLowerCase();
    const output: string[] = [];

    // Log history
    if (logToHistory) {
      this.addToHistory(line);
    }

    switch (cmd) {
      case 'help':
        output.push("╔═════════════════════════════════════════════════════════════════════════════╗");
        output.push("║                      NEXUSOS CORE SHELL COMMANDS INDEX                      ║");
        output.push("╠═════════════════════════════════════════════════════════════════════════════╣");
        output.push("║  help       : Lists all available commands and descriptions.               ║");
        output.push("║  scheduler  : Sets active scheduling strategy. Usage: scheduler <RR|FCFS>   ║");
        output.push("║  create     : Spawns process. Usage: create <name> <pri> <burst> <mem>      ║");
        output.push("║  kill       : Terminates a running process. Usage: kill <pid>               ║");
        output.push("║  run        : Run simulation ticks. Usage: run <ticks>                      ║");
        output.push("║  deadlock   : Executes Banker's algorithm safe sequence deadlock checks.    ║");
        output.push("║  theme      : Swaps color layouts. Usage: theme <classic|dark|matrix|custom>║");
        output.push("║  cpu        : Prints load factors, wait averages, and switches metrics.     ║");
        output.push("║  memory     : Displays physical and virtual memory map maps.                ║");
        output.push("║  resource   : Shows active hardware peripheral allocation tables.          ║");
        output.push("║  logs       : Outputs boot and scheduling events list.                      ║");
        output.push("║  history    : Displays command entry history.                               ║");
        output.push("║  version    : Prints simulator core release version details.               ║");
        output.push("║  date       : Prints standard simulated clock date and times.               ║");
        output.push("║  about      : Explains developer project scope and details.                ║");
        output.push("║  exit       : Shutdown terminal shell window immediately.                   ║");
        output.push("║  cd         : Navigates file system directories. Usage: cd <path>           ║");
        output.push("║  ls         : Lists folders and files. Usage: ls [<path>]                   ║");
        output.push("║  mkdir      : Creates directory nodes. Usage: mkdir <path>                  ║");
        output.push("║  touch      : Spawns text files. Usage: touch <path> [<content>]            ║");
        output.push("║  cat        : Reads file node content streams. Usage: cat <path>            ║");
        output.push("║  rm         : Deletes VFS nodes recursively. Usage: rm <path>               ║");
        output.push("║  mv         : Renames or shifts node directories. Usage: mv <src> <dest>    ║");
        output.push("║  clear      : Flushes text logs in prompt screen buffer.                    ║");
        output.push("╚═════════════════════════════════════════════════════════════════════════════╝");
        break;

      case 'scheduler':
        if (tokens.length < 2) {
          output.push(`Current CPU Scheduler Strategy: ${this.state.schedulerInfo.algorithm}`);
          output.push("Usage: scheduler <RR|FCFS|PRIORITY>");
          break;
        }
        const strategy = tokens[1].toUpperCase();
        if (strategy === 'RR' || strategy === 'ROUNDROBIN') {
          this.state.schedulerInfo.algorithm = 'Round Robin';
          this.log('Kernel', 'CPU scheduler swapped to Round Robin', 'INFO');
          output.push("Scheduler updated to Round Robin (Quantum = 2).");
        } else if (strategy === 'FCFS') {
          this.state.schedulerInfo.algorithm = 'First-Come, First-Served';
          this.log('Kernel', 'CPU scheduler swapped to FCFS', 'INFO');
          output.push("Scheduler updated to First-Come, First-Served.");
        } else if (strategy === 'PRIORITY') {
          this.state.schedulerInfo.algorithm = 'Priority Scheduling';
          this.log('Kernel', 'CPU scheduler swapped to Priority', 'INFO');
          output.push("Scheduler updated to Priority Scheduling.");
        } else {
          output.push(`Error: Unknown scheduler type '${tokens[1]}'. Use: RR, FCFS, or PRIORITY.`);
        }
        break;

      case 'create':
        if (tokens.length < 5) {
          output.push("Syntax Error: create <name> <priority> <burst> <memory>");
          break;
        }
        const pName = tokens[1];
        const pPri = parseInt(tokens[2]);
        const pBurst = parseInt(tokens[3]);
        const pMem = parseInt(tokens[4]);
        if (isNaN(pPri) || isNaN(pBurst) || isNaN(pMem)) {
          output.push("Error: priority, burst, and memory sizes must be integers.");
          break;
        }
        output.push("Command Accepted...");
        output.push(this.createProcess(pName, pPri, pBurst, pMem));
        break;

      case 'kill':
        if (tokens.length < 2) {
          output.push("Usage: kill <pid>");
          break;
        }
        const kPid = parseInt(tokens[1]);
        if (isNaN(kPid)) {
          output.push("Error: PID must be an integer.");
          break;
        }
        const procToKill = this.state.processes.find(p => p.pid === kPid && p.state !== 'TERMINATED');
        if (procToKill) {
          procToKill.state = 'TERMINATED';
          procToKill.completionTime = this.state.systemTick;
          this.deallocateMemory(kPid);
          this.log('Process', `Process ${procToKill.name} (PID: ${kPid}) killed by user`, 'WARNING');
          this.releaseResourcesForPid(kPid);
          if (this.state.activePid === kPid) {
            this.state.activePid = null;
            this.state.resources.cpuCore = 'Idle';
          }
          this.recalculateAverages();
          output.push(`Process '${procToKill.name}' (PID: ${kPid}) terminated successfully.`);
        } else {
          output.push(`Error: Active process with PID ${kPid} not found.`);
        }
        break;

      case 'run':
        if (tokens.length < 2) {
          output.push("Syntax Error: run <ticks>");
          break;
        }
        const ticks = parseInt(tokens[1]);
        if (isNaN(ticks) || ticks <= 0) {
          output.push("Error: tick parameters must be positive integers.");
          break;
        }
        output.push("Simulation Started...");
        break;

      case 'deadlock':
        output.push("[Kernel] Running graph deadlock checks and Banker's Algorithm scan...");
        const result = this.runBankersCheck();
        output.push(`Available Resources: [CPU: ${this.state.resources.cpuCore === 'Idle' ? 1 : 0}, Printer: ${this.state.resources.printer === 'Idle' ? 1 : 0}, Disk: ${this.state.resources.disk === 'Idle' ? 1 : 0}]`);
        if (result.safe) {
          output.push("🟢 STATUS: System is in a SAFE state.");
          output.push(`Safe execution sequence found: [${result.path.map(p => `PID:${p}`).join(' -> ')}]`);
        } else {
          output.push("🔴 WARNING: System is in an UNSAFE/DEADLOCKED state.");
          output.push("Detected circular wait dependency in allocated resource requests.");
        }
        break;

      case 'theme':
        if (tokens.length < 2) {
          output.push(`Current Active Theme: ${this.state.shellTheme}`);
          output.push("Usage: theme <classic|dark|matrix|custom>");
          break;
        }
        const th = tokens[1].toLowerCase();
        if (['classic', 'dark', 'matrix', 'custom'].includes(th)) {
          this.state.shellTheme = th as any;
          output.push(`UI theme transformed to '${th}'.`);
        } else {
          output.push(`Error: Theme '${tokens[1]}' not found. Available: classic, dark, matrix, custom.`);
        }
        break;

      case 'cpu':
        output.push("--- CPU WORKLOAD METRICS ---");
        output.push(`Load Factor         : ${this.state.schedulerInfo.cpuUtilization}%`);
        output.push(`Active Dispatcher   : ${this.state.schedulerInfo.algorithm}`);
        output.push(`Context Switches    : ${this.state.schedulerInfo.totalSwitches} switches`);
        output.push(`Queue Average Wait  : ${this.state.schedulerInfo.avgWaitTime} ms`);
        output.push(`Current Running PID : ${this.state.activePid || 'None (System Idle)'}`);
        break;

      case 'memory':
        output.push("--- PHYSICAL & VIRTUAL MEMORY MANAGER MAP ---");
        output.push(`Total Capacity   : 4096 KB`);
        const used = this.state.memoryMap.filter(m => m.allocated).reduce((acc, m) => acc + m.size, 0);
        output.push(`Allocated Space  : ${used} KB (${Math.round((used * 100) / 4096)}%)`);
        output.push(`Free Capacity    : ${4096 - used} KB`);
        output.push("Memory Partition Pages:");
        this.state.memoryMap.forEach(block => {
          output.push(`  [ADDR: ${block.startAddr.toString().padStart(4, '0')}] Size: ${block.size.toString().padStart(4, ' ')} KB | Status: ${block.allocated ? `PID:${block.pid} (Allocated)` : 'Free'}`);
        });
        break;

      case 'resource':
        output.push("--- HARDWARE DEVICE ALLOCATIONS ---");
        output.push(`CPU Core : ${this.state.resources.cpuCore}`);
        output.push(`Printer  : ${this.state.resources.printer}`);
        output.push(`Disk     : ${this.state.resources.disk}`);
        output.push(`Network  : ${this.state.resources.network}`);
        output.push(`Scanner  : ${this.state.resources.scanner}`);
        break;

      case 'logs':
        if (tokens[1] === 'clear') {
          this.state.logs = [];
          output.push("Kernel logs database wiped.");
        } else {
          output.push("--- KERNEL SYSTEM LOGS ---");
          this.state.logs.slice(-15).forEach(l => {
            output.push(`[${l.timeStr}] [${l.module}] ${l.message}`);
          });
        }
        break;

      case 'history':
        output.push("--- TERMINAL INPUT HISTORY LOGS ---");
        this.commandHistory.forEach((h, i) => {
          output.push(`  ${(i + 1).toString().padStart(2, ' ')}: ${h}`);
        });
        break;

      case 'version':
        output.push("NexusOS Operating System Simulator [Version 2.0.0]");
        output.push("Kernel Core compiled on TypeScript v6.0.2 compiler.");
        output.push("Active Mode: Administrator (Kernel Level).");
        break;

      case 'date':
        const d = new Date();
        output.push(`Simulated OS Tick Time : tick ${this.state.systemTick}`);
        output.push(`Current System Date    : ${d.toDateString()}`);
        output.push(`Current System Time    : ${d.toTimeString()}`);
        break;

      case 'about':
        output.push("--- NEXUSOS OPERATING SYSTEM SIMULATOR ---");
        output.push("This project is a high-fidelity OS dashboard simulator.");
        output.push("Developed to model kernel scheduling queues, dynamic Banker's safety matrices,");
        output.push("First-Fit memory defragmentation, and active device locking controllers.");
        break;

      case 'exit':
        output.push("Initiating operating system shutdown sequence...");
        output.push("__SHUTDOWN_APP__");
        break;

      case 'clear':
        output.push("__CLEAR_CONSOLE__");
        break;

      // --- VFS COMMANDS ---
      case 'cd':
        if (tokens.length < 2) {
          output.push("Usage: cd <path>");
          break;
        }
        const resPath = this.resolvePath(tokens[1]);
        if (resPath) {
          const targetNode = this.getNodeAtPath(resPath);
          if (targetNode && targetNode.type === 'dir') {
            this.cwdPath = resPath;
            this.state.shellCwd = '/' + this.cwdPath.join('/');
            output.push(`Directory changed to: ${this.state.shellCwd}`);
          } else {
            output.push(`cd: not a directory: ${tokens[1]}`);
          }
        } else {
          output.push(`cd: no such file or directory: ${tokens[1]}`);
        }
        break;

      case 'ls':
        const targetLs = tokens[1] ? this.resolvePath(tokens[1]) : [...this.cwdPath];
        if (targetLs) {
          const node = this.getNodeAtPath(targetLs);
          if (node && node.type === 'dir' && node.children) {
            output.push(`Contents of /${targetLs.join('/')}:`);
            Object.keys(node.children).forEach(k => {
              const child = node.children![k];
              output.push(`  ${child.type === 'dir' ? 'DIR ' : 'FILE'}  ${child.name}`);
            });
          } else {
            output.push(`ls: not a directory: ${tokens[1]}`);
          }
        } else {
          output.push(`ls: no such directory: ${tokens[1]}`);
        }
        break;

      case 'mkdir':
        if (tokens.length < 2) {
          output.push("Usage: mkdir <path>");
          break;
        }
        const dirName = tokens[1];
        // Split path to find parent folder
        const pathParts = dirName.split('/').filter(Boolean);
        const folderName = pathParts.pop();
        if (!folderName) {
          output.push("Error: Invalid directory name.");
          break;
        }
        const parentPath = dirName.startsWith('/')
          ? pathParts
          : [...this.cwdPath, ...pathParts];
        
        const parentNode = this.getNodeAtPath(parentPath);
        if (parentNode && parentNode.type === 'dir') {
          if (!parentNode.children) parentNode.children = {};
          if (parentNode.children[folderName]) {
            output.push(`mkdir: folder already exists: ${folderName}`);
          } else {
            parentNode.children[folderName] = {
              name: folderName,
              type: 'dir',
              children: {}
            };
            output.push(`Directory /${[...parentPath, folderName].join('/')} created.`);
          }
        } else {
          output.push("mkdir: parent directory does not exist.");
        }
        break;

      case 'touch':
        if (tokens.length < 2) {
          output.push("Usage: touch <path> [<content>]");
          break;
        }
        const fName = tokens[1];
        const fContent = tokens.slice(2).join(' ');
        const fParts = fName.split('/').filter(Boolean);
        const fileName = fParts.pop();
        if (!fileName) {
          output.push("Error: Invalid file name.");
          break;
        }
        const fParentPath = fName.startsWith('/')
          ? fParts
          : [...this.cwdPath, ...fParts];
        
        const fParentNode = this.getNodeAtPath(fParentPath);
        if (fParentNode && fParentNode.type === 'dir') {
          if (!fParentNode.children) fParentNode.children = {};
          fParentNode.children[fileName] = {
            name: fileName,
            type: 'file',
            content: fContent || ''
          };
          output.push(`File /${[...fParentPath, fileName].join('/')} written.`);
        } else {
          output.push("touch: parent directory does not exist.");
        }
        break;

      case 'cat':
        if (tokens.length < 2) {
          output.push("Usage: cat <path>");
          break;
        }
        const catPath = this.resolvePath(tokens[1]);
        if (catPath) {
          const node = this.getNodeAtPath(catPath);
          if (node && node.type === 'file') {
            output.push(node.content || "");
          } else {
            output.push(`cat: not a file: ${tokens[1]}`);
          }
        } else {
          output.push(`cat: file not found: ${tokens[1]}`);
        }
        break;

      case 'rm':
        if (tokens.length < 2) {
          output.push("Usage: rm <path>");
          break;
        }
        const rmPath = this.resolvePath(tokens[1]);
        if (rmPath) {
          const delName = rmPath.pop()!;
          const parent = this.getNodeAtPath(rmPath);
          if (parent && parent.children && parent.children[delName]) {
            delete parent.children[delName];
            output.push(`Node '${delName}' deleted successfully.`);
          } else {
            output.push(`rm: target not found.`);
          }
        } else {
          output.push(`rm: target path not found: ${tokens[1]}`);
        }
        break;

      case 'mv':
        if (tokens.length < 3) {
          output.push("Usage: mv <src> <dest>");
          break;
        }
        const srcPath = this.resolvePath(tokens[1]);
        if (!srcPath) {
          output.push(`mv: source path not found: ${tokens[1]}`);
          break;
        }
        const srcName = srcPath.pop()!;
        const srcParent = this.getNodeAtPath(srcPath);
        const nodeToMove = srcParent?.children?.[srcName];

        if (!srcParent || !nodeToMove) {
          output.push("mv: source file error.");
          break;
        }

        const destPath = this.resolvePath(tokens[2]);
        if (destPath) {
          const destNode = this.getNodeAtPath(destPath);
          if (destNode && destNode.type === 'dir') {
            if (!destNode.children) destNode.children = {};
            destNode.children[srcName] = nodeToMove;
            delete srcParent.children![srcName];
            output.push(`Node '${srcName}' relocated to /${destPath.join('/')}.`);
          } else {
            output.push(`mv: destination is not a directory: ${tokens[2]}`);
          }
        } else {
          // Attempting rename inside the parent of dest
          const destParts = tokens[2].split('/').filter(Boolean);
          const newName = destParts.pop()!;
          const destParentPath = tokens[2].startsWith('/')
            ? destParts
            : [...this.cwdPath, ...destParts];
          const destParent = this.getNodeAtPath(destParentPath);

          if (destParent && destParent.type === 'dir') {
            if (!destParent.children) destParent.children = {};
            nodeToMove.name = newName;
            destParent.children[newName] = nodeToMove;
            delete srcParent.children![srcName];
            output.push(`Node '${srcName}' renamed to '${newName}'.`);
          } else {
            output.push(`mv: invalid destination: ${tokens[2]}`);
          }
        }
        break;

      default:
        output.push(`Command not found: '${tokens[0]}'. Type 'help' for references.`);
        break;
    }

    return output;
  }
}

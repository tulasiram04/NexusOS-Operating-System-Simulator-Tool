import React, { useState, useEffect, useRef } from 'react';
import { NexusKernel } from './simulator/kernel';
import type { SimulatorState } from './simulator/kernel';
import './App.css';
const kernel = new NexusKernel();

export default function App() {
  const [state, setState] = useState<SimulatorState>(kernel.getState());
  const [consoleLines, setConsoleLines] = useState<string[]>([
    "NexusOS Core Simulator v2.0.0 Ready.",
    "Type 'help' to see available commands.",
    "Try creating a process: create chrome 2 10 512",
    "Then run it for some ticks: run 30",
    ""
  ]);
  const [terminalInput, setTerminalInput] = useState<string>("");
  const [historyIndex, setHistoryIndex] = useState<number>(-1);
  const [tempInput, setTempInput] = useState<string>("");
  const [runRemainingTicks, setRunRemainingTicks] = useState<number>(0);
  const [isAutoRunning, setIsAutoRunning] = useState<boolean>(false);
  const [isSimulating, setIsSimulating] = useState<boolean>(false);
  const [terminalHeight, setTerminalHeight] = useState<number>(110);
  const [isDraggingTerminal, setIsDraggingTerminal] = useState<boolean>(false);
  const startDragY = useRef<number>(0);
  const startDragHeight = useRef<number>(0);
  const [selectedProcessPid, setSelectedProcessPid] = useState<number | null>(null);
  const [ganttHistory, setGanttHistory] = useState<Array<{ tick: number, pid: number | null, name: string }>>([]);
  const [activeMenu, setActiveMenu] = useState<'file' | 'view' | 'tools' | 'help' | null>(null);
  const [modal, setModal] = useState<{
    isOpen: boolean;
    title: string;
    message: React.ReactNode;
    type: 'help' | 'version' | 'about' | null;
  }>({
    isOpen: false,
    title: '',
    message: '',
    type: null
  });

  const consoleEndRef = useRef<HTMLDivElement>(null);
  const terminalInputRef = useRef<HTMLInputElement>(null);

  // Auto-scroll terminal console to bottom
  useEffect(() => {
    consoleEndRef.current?.scrollIntoView({ behavior: 'smooth' });
  }, [consoleLines]);

  // Simulation run tick worker loop
  useEffect(() => {
    const hasTicks = runRemainingTicks > 0;
    if (hasTicks || isAutoRunning) {
      setIsSimulating(true);
      const timer = setInterval(() => {
        kernel.tick();
        setState(kernel.getState());
        setRunRemainingTicks(prev => {
          if (prev > 0) {
            return prev - 1;
          }
          return 0;
        });
      }, 1000); // slowed down transition ticks to 1 second
      return () => clearInterval(timer);
    } else {
      setIsSimulating(false);
    }
  }, [runRemainingTicks > 0, isAutoRunning]);


  // Maintain CPU scheduler Gantt execution chart history
  useEffect(() => {
    if (state.systemTick === 0) {
      setGanttHistory([]);
      return;
    }
    const activeProc = state.processes.find(p => p.pid === state.activePid);
    const activeName = state.activePid === null ? 'Idle' : (activeProc ? activeProc.name : 'System');
    
    setGanttHistory(prev => {
      if (prev.length > 0 && prev[prev.length - 1].tick === state.systemTick) {
        return prev;
      }
      const newHistory = [...prev, { tick: state.systemTick, pid: state.activePid, name: activeName }];
      if (newHistory.length > 28) {
        newHistory.shift();
      }
      return newHistory;
    });
  }, [state.systemTick, state.activePid, state.processes]);

  const handleMouseDown = (e: React.MouseEvent) => {
    setIsDraggingTerminal(true);
    startDragY.current = e.clientY;
    startDragHeight.current = terminalHeight;
    e.preventDefault();
  };

  useEffect(() => {
    const handleMouseMove = (e: MouseEvent) => {
      if (!isDraggingTerminal) return;
      const deltaY = e.clientY - startDragY.current;
      const newHeight = startDragHeight.current - deltaY;
      if (newHeight >= 65 && newHeight <= 450) {
        setTerminalHeight(newHeight);
      }
    };

    const handleMouseUp = () => {
      setIsDraggingTerminal(false);
    };

    if (isDraggingTerminal) {
      window.addEventListener('mousemove', handleMouseMove);
      window.addEventListener('mouseup', handleMouseUp);
    }

    return () => {
      window.removeEventListener('mousemove', handleMouseMove);
      window.removeEventListener('mouseup', handleMouseUp);
    };
  }, [isDraggingTerminal]);

  const handleTerminalSubmit = (e: React.FormEvent) => {
    e.preventDefault();
    const rawLine = terminalInput.trim();
    if (!rawLine) return;

    kernel.addToHistory(rawLine);

    // Helper to split commands dynamically
    const splitCommands = (line: string): string[] => {
      let rawCmds = line.split(/[\r\n]+/);
      let resolvedCmds: string[] = [];
      const keywords = ['help', 'scheduler', 'create', 'kill', 'run', 'deadlock', 'theme', 'cpu', 'memory', 'resource', 'logs', 'history', 'version', 'date', 'about', 'exit', 'cd', 'ls', 'mkdir', 'touch', 'cat', 'rm', 'mv', 'clear'];

      for (const raw of rawCmds) {
        const trimmed = raw.trim();
        if (!trimmed) continue;
        const parts = trimmed.replace(/&&/g, ';').split(';');
        for (let part of parts) {
          part = part.trim();
          if (!part) continue;
          const tokens = part.split(/\s+/);
          let currentCmdTokens: string[] = [];
          
          for (let i = 0; i < tokens.length; i++) {
            const token = tokens[i];
            const lowerToken = token.toLowerCase();
            if (currentCmdTokens.length > 0 && keywords.includes(lowerToken)) {
              const currentCmd = currentCmdTokens[0].toLowerCase();
              let isComplete = false;
              if (currentCmd === 'create' && currentCmdTokens.length >= 5) {
                isComplete = true;
              } else if ((currentCmd === 'run' || currentCmd === 'kill' || currentCmd === 'cd' || currentCmd === 'mkdir' || currentCmd === 'cat' || currentCmd === 'rm') && currentCmdTokens.length >= 2) {
                isComplete = true;
              } else if (['help', 'deadlock', 'cpu', 'memory', 'resource', 'logs', 'history', 'version', 'date', 'about', 'exit', 'clear', 'ls'].includes(currentCmd)) {
                isComplete = true;
              }
              
              if (isComplete) {
                resolvedCmds.push(currentCmdTokens.join(' '));
                currentCmdTokens = [token];
                continue;
              }
            }
            currentCmdTokens.push(token);
          }
          if (currentCmdTokens.length > 0) {
            resolvedCmds.push(currentCmdTokens.join(' '));
          }
        }
      }
      return resolvedCmds;
    };

    const commandsToRun = splitCommands(rawLine);
    let currentConsoleLines = [...consoleLines];
    let latestState = state;

    for (const cmdLine of commandsToRun) {
      currentConsoleLines.push(`admin@nexusos:${latestState.shellCwd}$ ${cmdLine}`);
      const tokens = cmdLine.split(/\s+/);
      const cmd = tokens[0].toLowerCase();
      
      if (cmd === 'clear') {
        currentConsoleLines = [];
        continue;
      }

      if (cmd === 'run') {
        const ticks = parseInt(tokens[1]);
        if (!isNaN(ticks) && ticks > 0) {
          setRunRemainingTicks(prev => prev + ticks);
        }
      }

      const output = kernel.executeCommand(cmdLine);
      
      if (output.includes("__SHUTDOWN_APP__")) {
        const api = (window as any).electronAPI;
        if (api) api.close();
        else window.close();
        return;
      }
      
      if (output.includes("__CLEAR_CONSOLE__")) {
        currentConsoleLines = [];
      } else {
        currentConsoleLines.push(...output);
      }
      
      latestState = kernel.getState();
    }

    setConsoleLines(currentConsoleLines);
    setTerminalInput("");
    setHistoryIndex(-1);
    setTempInput("");
    setState(latestState);
  };

  const handleTerminalKeyDown = (e: React.KeyboardEvent<HTMLInputElement>) => {
    const history = kernel.getCommandHistory();
    if (e.key === 'ArrowUp') {
      e.preventDefault();
      if (history.length === 0) return;
      
      let nextIndex = historyIndex;
      if (historyIndex === -1) {
        setTempInput(terminalInput);
        nextIndex = history.length - 1;
      } else if (historyIndex > 0) {
        nextIndex = historyIndex - 1;
      } else {
        return;
      }
      
      setHistoryIndex(nextIndex);
      setTerminalInput(history[nextIndex]);
    } else if (e.key === 'ArrowDown') {
      e.preventDefault();
      if (historyIndex === -1) return;
      
      if (historyIndex < history.length - 1) {
        const nextIndex = historyIndex + 1;
        setHistoryIndex(nextIndex);
        setTerminalInput(history[nextIndex]);
      } else {
        setHistoryIndex(-1);
        setTerminalInput(tempInput);
      }
    }
  };

  const runMenuCommand = (commandLine: string) => {
    const newLines = [...consoleLines, `admin@nexusos:${state.shellCwd}$ ${commandLine}`];
    const output = kernel.executeCommand(commandLine);
    
    if (output.includes("__SHUTDOWN_APP__")) {
      const api = (window as any).electronAPI;
      if (api) {
        api.close();
      } else {
        window.close();
      }
      return;
    }
    
    if (output.includes("__CLEAR_CONSOLE__")) {
      setConsoleLines([]);
    } else {
      setConsoleLines([...newLines, ...output]);
    }
    
    setState(kernel.getState());
    setActiveMenu(null);
  };

  const openHelpModal = (type: 'help' | 'version' | 'about') => {
    setActiveMenu(null);
    if (type === 'help') {
      setModal({
        isOpen: true,
        title: 'Command Index',
        type: 'help',
        message: (
          <div style={{ display: 'flex', flexDirection: 'column', gap: '6px', width: '100%' }}>
            <div style={{ fontWeight: 'bold' }}>Available Terminal Commands:</div>
            <div className="win-inset" style={{ height: '180px', overflowY: 'auto', padding: '4px', fontSize: '11px', display: 'flex', flexDirection: 'column', gap: '6px', backgroundColor: '#fff', border: '2px inset var(--win-border-light)', color: '#000' }}>
              <div style={{ display: 'grid', gridTemplateColumns: '100px 1fr', gap: '2px', borderBottom: '1px solid #eee', paddingBottom: '2px' }}>
                <span style={{ fontWeight: 'bold' }}>help</span>
                <span>Lists all available commands.</span>
              </div>
              <div style={{ display: 'grid', gridTemplateColumns: '100px 1fr', gap: '2px', borderBottom: '1px solid #eee', paddingBottom: '2px' }}>
                <span style={{ fontWeight: 'bold' }}>scheduler &lt;RR|FCFS&gt;</span>
                <span>Sets CPU strategy (RR|FCFS|PRIORITY).</span>
              </div>
              <div style={{ display: 'grid', gridTemplateColumns: '100px 1fr', gap: '2px', borderBottom: '1px solid #eee', paddingBottom: '2px' }}>
                <span style={{ fontWeight: 'bold' }}>create &lt;n&gt; &lt;p&gt; &lt;b&gt; &lt;m&gt;</span>
                <span>Spawns process with priority, burst, memory.</span>
              </div>
              <div style={{ display: 'grid', gridTemplateColumns: '100px 1fr', gap: '2px', borderBottom: '1px solid #eee', paddingBottom: '2px' }}>
                <span style={{ fontWeight: 'bold' }}>run &lt;ticks&gt;</span>
                <span>Runs simulation ticks.</span>
              </div>
              <div style={{ display: 'grid', gridTemplateColumns: '100px 1fr', gap: '2px', borderBottom: '1px solid #eee', paddingBottom: '2px' }}>
                <span style={{ fontWeight: 'bold' }}>deadlock</span>
                <span>Executes Banker's deadlock safety check.</span>
              </div>
              <div style={{ display: 'grid', gridTemplateColumns: '100px 1fr', gap: '2px', borderBottom: '1px solid #eee', paddingBottom: '2px' }}>
                <span style={{ fontWeight: 'bold' }}>theme &lt;type&gt;</span>
                <span>Swaps layouts (classic, dark, matrix, custom).</span>
              </div>
              <div style={{ display: 'grid', gridTemplateColumns: '100px 1fr', gap: '2px', borderBottom: '1px solid #eee', paddingBottom: '2px' }}>
                <span style={{ fontWeight: 'bold' }}>cpu</span>
                <span>Prints CPU load and switches metrics.</span>
              </div>
              <div style={{ display: 'grid', gridTemplateColumns: '100px 1fr', gap: '2px', borderBottom: '1px solid #eee', paddingBottom: '2px' }}>
                <span style={{ fontWeight: 'bold' }}>memory</span>
                <span>Displays physical/virtual memory maps.</span>
              </div>
              <div style={{ display: 'grid', gridTemplateColumns: '100px 1fr', gap: '2px', borderBottom: '1px solid #eee', paddingBottom: '2px' }}>
                <span style={{ fontWeight: 'bold' }}>resource</span>
                <span>Shows active hardware allocations.</span>
              </div>
              <div style={{ display: 'grid', gridTemplateColumns: '100px 1fr', gap: '2px', borderBottom: '1px solid #eee', paddingBottom: '2px' }}>
                <span style={{ fontWeight: 'bold' }}>logs [clear]</span>
                <span>Outputs boot and scheduling events.</span>
              </div>
              <div style={{ display: 'grid', gridTemplateColumns: '100px 1fr', gap: '2px', borderBottom: '1px solid #eee', paddingBottom: '2px' }}>
                <span style={{ fontWeight: 'bold' }}>history</span>
                <span>Displays command entry history logs.</span>
              </div>
              <div style={{ display: 'grid', gridTemplateColumns: '100px 1fr', gap: '2px', borderBottom: '1px solid #eee', paddingBottom: '2px' }}>
                <span style={{ fontWeight: 'bold' }}>ls / cd / mkdir</span>
                <span>VFS directory navigation and creation.</span>
              </div>
              <div style={{ display: 'grid', gridTemplateColumns: '100px 1fr', gap: '2px', borderBottom: '1px solid #eee', paddingBottom: '2px' }}>
                <span style={{ fontWeight: 'bold' }}>touch / cat / rm</span>
                <span>VFS file manipulation and removal.</span>
              </div>
            </div>
          </div>
        )
      });
    } else if (type === 'version') {
      setModal({
        isOpen: true,
        title: 'Version Details',
        type: 'version',
        message: (
          <div style={{ display: 'flex', flexDirection: 'column', gap: '6px', width: '100%' }}>
            <div style={{ fontWeight: 'bold' }}>NexusOS Control Center Engine:</div>
            <div style={{ display: 'grid', gridTemplateColumns: '110px 1fr', gap: '6px 4px', fontSize: '11px' }}>
              <span style={{ color: 'var(--win-border-dark)', fontWeight: 'bold' }}>Core Version:</span>
              <span>v2.0.0 (C++20 kernel backend)</span>
              <span style={{ color: 'var(--win-border-dark)', fontWeight: 'bold' }}>V8 Runtime:</span>
              <span>Chromium v130 (Electron host)</span>
              <span style={{ color: 'var(--win-border-dark)', fontWeight: 'bold' }}>React Target:</span>
              <span>React v19.2.7 (Tailored CSS)</span>
              <span style={{ color: 'var(--win-border-dark)', fontWeight: 'bold' }}>Storage Subsystem:</span>
              <span>FAT16 Virtual RAM Disk</span>
              <span style={{ color: 'var(--win-border-dark)', fontWeight: 'bold' }}>Host OS Platform:</span>
              <span>Windows x64 Native Win32</span>
            </div>
          </div>
        )
      });
    } else if (type === 'about') {
      setModal({
        isOpen: true,
        title: 'About NexusOS',
        type: 'about',
        message: (
          <div style={{ display: 'flex', flexDirection: 'column', gap: '8px', width: '100%' }}>
            <div style={{ fontWeight: 'bold', fontSize: '12px' }}>NexusOS Control Center</div>
            <div style={{ fontSize: '10px', color: 'var(--win-border-dark)' }}>Version 2.0.0 (Production Release)</div>
            <div style={{ height: '2px', borderBottom: '1px solid #ffffff', borderTop: '1px solid #808080', margin: '2px 0' }} />
            <div style={{ fontSize: '11px', lineHeight: '1.4' }}>An agentic, multi-threaded C++ Operating System kernel and hardware simulator hosting a virtual console, process management, memory paging maps, resource scheduling, and Bankers safety checking algorithms.</div>
            <div style={{ marginTop: '8px', fontSize: '10px', color: 'var(--win-border-dark)' }}>© 2026 NexusOS Systems, Inc. All rights reserved.</div>
          </div>
        )
      });
    }
  };

  const focusTerminal = () => {
    terminalInputRef.current?.focus();
  };

  // Helper stats
  const usedRAM = state.memoryMap.filter(m => m.allocated).reduce((acc, m) => acc + m.size, 0);
  const freeRAM = 4096 - usedRAM;
  const runningProcess = state.processes.find(p => p.state === 'RUNNING');

  // Trigger quick toolbar commands
  const handleToolbarRun = () => {
    setConsoleLines(prev => [...prev, `admin@nexusos:${state.shellCwd}$ run`]);
    setIsAutoRunning(true);
    kernel.log('Scheduler', 'Continuous simulation started by user', 'INFO');
    setState(kernel.getState());
  };

  const handleToolbarStop = () => {
    setIsAutoRunning(false);
    setRunRemainingTicks(0);
    setConsoleLines(prev => [...prev, "Simulation paused by user."]);
    kernel.log('Scheduler', 'Simulation stopped by user', 'INFO');
    setState(kernel.getState());
  };

  const handleToolbarClear = () => {
    setConsoleLines([]);
  };

  // Keyboard F-key shortcuts
  useEffect(() => {
    const handleKeyDown = (e: KeyboardEvent) => {
      if (e.key === 'F1') {
        e.preventDefault();
        openHelpModal('help');
      } else if (e.key === 'F2') {
        e.preventDefault();
        setConsoleLines([]);
      } else if (e.key === 'F3') {
        e.preventDefault();
        if (selectedProcessPid !== null) {
          const newLines = [...consoleLines, `admin@nexusos:${state.shellCwd}$ kill ${selectedProcessPid}`];
          const output = kernel.executeCommand(`kill ${selectedProcessPid}`);
          setConsoleLines([...newLines, ...output]);
          setState(kernel.getState());
        } else {
          setConsoleLines(prev => [...prev, "Error: No process selected in Process Table to kill. Click a process row first."]);
        }
      } else if (e.key === 'F4') {
        e.preventDefault();
        const newLines = [...consoleLines, `admin@nexusos:${state.shellCwd}$ memory`];
        const output = kernel.executeCommand('memory');
        setConsoleLines([...newLines, ...output]);
        setState(kernel.getState());
      } else if (e.key === 'F5') {
        e.preventDefault();
        const newLines = [...consoleLines, `admin@nexusos:${state.shellCwd}$ cpu`];
        const output = kernel.executeCommand('cpu');
        setConsoleLines([...newLines, ...output]);
        setState(kernel.getState());
      } else if (e.key === 'F6') {
        e.preventDefault();
        const newLines = [...consoleLines, `admin@nexusos:${state.shellCwd}$ logs`];
        const output = kernel.executeCommand('logs');
        setConsoleLines([...newLines, ...output]);
        setState(kernel.getState());
      } else if (e.code === 'Space') {
        const activeEl = document.activeElement;
        const isInput = activeEl && (
          activeEl.tagName === 'INPUT' || 
          activeEl.tagName === 'TEXTAREA' || 
          (activeEl instanceof HTMLElement && activeEl.isContentEditable)
        );
        if (!isInput) {
          e.preventDefault();
          if (isAutoRunning) {
            handleToolbarStop();
          } else {
            handleToolbarRun();
          }
        }
      }
    };
    window.addEventListener('keydown', handleKeyDown);
    return () => window.removeEventListener('keydown', handleKeyDown);
  }, [selectedProcessPid, consoleLines, state.shellCwd, isAutoRunning]);

  // Helper render notifications checklist
  const lastLogProcess = state.logs.slice().reverse().find(l => l.module === 'Process');
  const lastLogMemory = state.logs.slice().reverse().find(l => l.module === 'Memory');
  const lastLogScheduler = state.logs.slice().reverse().find(l => l.module === 'Scheduler');

  return (
    <div className="win-panel outset" data-theme={state.shellTheme} style={{ width: '100vw', height: '100vh', display: 'flex', flexDirection: 'column' }}>
      
      {/* 1. Windows XP style Titlebar */}
      <div className="win-titlebar">
        <span style={{ display: 'flex', alignItems: 'center', gap: '6px' }}>
          <span style={{ fontSize: '14px' }}>💻</span>
          NexusOS Control Center v2.0.0 - Modern C++ Operating System Simulator
        </span>
        <div style={{ display: 'flex' }}>
          <button className="win-titlebar-btn" aria-label="Minimize" onClick={() => (window as any).electronAPI?.minimize()}>
            <svg width="6" height="2" viewBox="0 0 6 2" fill="none" xmlns="http://www.w3.org/2000/svg">
              <path fill="currentColor" d="M0 0h6v2H0z"/>
            </svg>
          </button>
          <button className="win-titlebar-btn" aria-label="Maximize" onClick={() => (window as any).electronAPI?.maximize()}>
            <svg width="9" height="9" viewBox="0 0 9 9" fill="none" xmlns="http://www.w3.org/2000/svg">
              <path fillRule="evenodd" clipRule="evenodd" d="M9 0H0v9h9V0zM8 2H1v6h7V2z" fill="currentColor"/>
            </svg>
          </button>
          <button className="win-titlebar-btn" aria-label="Close" onClick={() => (window as any).electronAPI ? (window as any).electronAPI.close() : window.close()}>
            <svg width="8" height="7" viewBox="0 0 8 7" fill="none" xmlns="http://www.w3.org/2000/svg">
              <path fillRule="evenodd" clipRule="evenodd" d="M0 0h2v1h1v1h2V1h1V0h2v1H7v1H6v1H5v1h1v1h1v1h1v1H6V6H5V5H3v1H2v1H0V6h1V5h1V4h1V3H2V2H1V1H0V0z" fill="currentColor"/>
            </svg>
          </button>
        </div>
      </div>

      {/* 2. Menu Bar */}
      <div style={{ display: 'flex', backgroundColor: 'var(--win-bg)', padding: '2px 4px', borderBottom: '1px solid var(--win-border-dark)', position: 'relative', zIndex: 1000, gap: '4px' }}>
        
        {/* Overlay for closing menu */}
        {activeMenu && (
          <div 
            style={{ position: 'fixed', top: 0, left: 0, width: '100vw', height: '100vh', backgroundColor: 'transparent', zIndex: 998 }} 
            onClick={() => setActiveMenu(null)}
          />
        )}

        {/* File Menu */}
        <div style={{ position: 'relative', zIndex: 999 }}>
          <div 
            className="win-menu-item"
            style={{ 
              fontSize: '11px', 
              padding: '2px 6px', 
              cursor: 'pointer', 
              backgroundColor: activeMenu === 'file' ? '#0a246a' : 'transparent',
              color: activeMenu === 'file' ? '#ffffff' : 'inherit'
            }}
            onClick={() => setActiveMenu(activeMenu === 'file' ? null : 'file')}
          >
            File
          </div>
          {activeMenu === 'file' && (
            <div className="win-dropdown win-outset" style={{ position: 'absolute', top: '100%', left: 0, display: 'flex', flexDirection: 'column', minWidth: '120px', zIndex: 999 }}>
              <div className="win-dropdown-item" onClick={() => runMenuCommand('clear')}>Clear Console</div>
              <div className="win-dropdown-item" onClick={() => { setActiveMenu(null); window.location.reload(); }}>Reboot System</div>
              <div style={{ height: '2px', borderBottom: '1px solid #ffffff', borderTop: '1px solid #808080', margin: '4px 2px' }} />
              <div className="win-dropdown-item" onClick={() => { setActiveMenu(null); (window as any).electronAPI ? (window as any).electronAPI.close() : window.close(); }}>Exit</div>
            </div>
          )}
        </div>

        {/* View Menu */}
        <div style={{ position: 'relative', zIndex: 999 }}>
          <div 
            className="win-menu-item"
            style={{ 
              fontSize: '11px', 
              padding: '2px 6px', 
              cursor: 'pointer', 
              backgroundColor: activeMenu === 'view' ? '#0a246a' : 'transparent',
              color: activeMenu === 'view' ? '#ffffff' : 'inherit'
            }}
            onClick={() => setActiveMenu(activeMenu === 'view' ? null : 'view')}
          >
            View
          </div>
          {activeMenu === 'view' && (
            <div className="win-dropdown win-outset" style={{ position: 'absolute', top: '100%', left: 0, display: 'flex', flexDirection: 'column', minWidth: '120px', zIndex: 999 }}>
              <div className="win-dropdown-item" onClick={() => runMenuCommand('theme classic')}>Classic Theme</div>
              <div className="win-dropdown-item" onClick={() => runMenuCommand('theme dark')}>Dark Theme</div>
              <div className="win-dropdown-item" onClick={() => runMenuCommand('theme matrix')}>Matrix Theme</div>
              <div className="win-dropdown-item" onClick={() => runMenuCommand('theme custom')}>Custom Theme</div>
            </div>
          )}
        </div>

        {/* Tools Menu */}
        <div style={{ position: 'relative', zIndex: 999 }}>
          <div 
            className="win-menu-item"
            style={{ 
              fontSize: '11px', 
              padding: '2px 6px', 
              cursor: 'pointer', 
              backgroundColor: activeMenu === 'tools' ? '#0a246a' : 'transparent',
              color: activeMenu === 'tools' ? '#ffffff' : 'inherit'
            }}
            onClick={() => setActiveMenu(activeMenu === 'tools' ? null : 'tools')}
          >
            Tools
          </div>
          {activeMenu === 'tools' && (
            <div className="win-dropdown win-outset" style={{ position: 'absolute', top: '100%', left: 0, display: 'flex', flexDirection: 'column', minWidth: '180px', zIndex: 999 }}>
              <div className="win-dropdown-item" onClick={() => runMenuCommand('deadlock')}>Run Banker's Check</div>
              <div style={{ height: '2px', borderBottom: '1px solid #ffffff', borderTop: '1px solid #808080', margin: '4px 2px' }} />
              <div style={{ padding: '2px 10px', fontSize: '9px', fontWeight: 'bold', color: '#555' }}>CPU SCHEDULER</div>
              <div className="win-dropdown-item" onClick={() => runMenuCommand('scheduler RR')}>Round Robin (RR)</div>
              <div className="win-dropdown-item" onClick={() => runMenuCommand('scheduler FCFS')}>First-Come First-Served</div>
              <div className="win-dropdown-item" onClick={() => runMenuCommand('scheduler Priority')}>Priority Scheduling</div>
              <div style={{ height: '2px', borderBottom: '1px solid #ffffff', borderTop: '1px solid #808080', margin: '4px 2px' }} />
              <div className="win-dropdown-item" onClick={() => runMenuCommand('logs clear')}>Clear System Logs</div>
            </div>
          )}
        </div>

        {/* Help Menu */}
        <div style={{ position: 'relative', zIndex: 999 }}>
          <div 
            className="win-menu-item"
            style={{ 
              fontSize: '11px', 
              padding: '2px 6px', 
              cursor: 'pointer', 
              backgroundColor: activeMenu === 'help' ? '#0a246a' : 'transparent',
              color: activeMenu === 'help' ? '#ffffff' : 'inherit'
            }}
            onClick={() => setActiveMenu(activeMenu === 'help' ? null : 'help')}
          >
            Help
          </div>
          {activeMenu === 'help' && (
            <div className="win-dropdown win-outset" style={{ position: 'absolute', top: '100%', left: 0, display: 'flex', flexDirection: 'column', minWidth: '140px', zIndex: 999 }}>
              <div className="win-dropdown-item" onClick={() => openHelpModal('help')}>Command Index</div>
              <div className="win-dropdown-item" onClick={() => openHelpModal('version')}>Version Details</div>
              <div className="win-dropdown-item" onClick={() => openHelpModal('about')}>About Simulator</div>
            </div>
          )}
        </div>

      </div>

      {/* 3. Toolbar Icon Controls */}
      <div style={{ display: 'flex', gap: '6px', padding: '4px 8px', backgroundColor: 'var(--win-bg)', borderBottom: '2px solid var(--win-border-dark)', alignItems: 'center' }}>
        <button className="win-btn" onClick={handleToolbarRun} disabled={isSimulating || isAutoRunning} style={{ display: 'flex', alignItems: 'center', gap: '4px', height: '22px' }}>
          <span style={{ color: 'green' }}>▶</span> Run
        </button>
        <button className="win-btn" onClick={handleToolbarStop} style={{ display: 'flex', alignItems: 'center', gap: '4px', height: '22px' }}>
          <span style={{ color: 'red' }}>■</span> Stop
        </button>
        <button className="win-btn" onClick={handleToolbarClear} style={{ display: 'flex', alignItems: 'center', gap: '4px', height: '22px' }}>
          <span>🗑</span> Clear
        </button>
        <div className="win-divider-v" style={{ height: '18px' }}></div>
        <button className="win-btn" onClick={() => openHelpModal('help')} style={{ display: 'flex', alignItems: 'center', gap: '4px', height: '22px' }}>
          <span>❓</span> Help
        </button>
      </div>

      {/* 4. NexusOS System Title Strip */}
      <div style={{
        display: 'flex',
        backgroundColor: '#000080',
        color: '#ffffff',
        padding: '3px 8px',
        fontSize: '11px',
        fontWeight: 'bold',
        justifyContent: 'space-between',
        alignItems: 'center'
      }}>
        <span>NEXUSOS CONTROL CENTER</span>
        <div style={{ display: 'flex', gap: '15px' }}>
          <span>User: admin</span>
          <span>|</span>
          <span>Scheduler: {state.schedulerInfo.algorithm} (Q={state.schedulerInfo.quantum})</span>
          <span>|</span>
          <span>Kernel: v2.0.0</span>
          <span>|</span>
          <span>Tick: {state.systemTick}</span>
          <span>|</span>
          <span>Uptime: {Math.floor(state.uptimeSeconds / 3600).toString().padStart(2, '0')}:{Math.floor((state.uptimeSeconds % 3600) / 60).toString().padStart(2, '0')}:{Math.floor(state.uptimeSeconds % 60).toString().padStart(2, '0')}</span>
          <span>|</span>
          <span>Mode: Kernel</span>
        </div>
        <span style={{ display: 'flex', alignItems: 'center', gap: '4px' }}>
          <span style={{ width: '8px', height: '8px', borderRadius: '50%', backgroundColor: 'var(--status-ok)', display: 'inline-block' }}></span>
          System Healthy
        </span>
      </div>

      {/* 5. Main Dashboard Panels Layout Grid */}
      <div style={{ display: 'flex', flex: '1', backgroundColor: '#808080', padding: '6px', gap: '6px', overflowY: 'auto', overflowX: 'hidden' }}>
        
        {/* LEFT COLUMN: Overview, History, Queues, Info (width 530px) */}
        <div style={{ width: '530px', display: 'flex', flexDirection: 'column', gap: '6px', flexShrink: 0 }}>
          
          {/* LIVE SYSTEM OVERVIEW */}
          <div className="win-panel" style={{ display: 'flex', flexDirection: 'column' }}>
            <div className="win-header">LIVE SYSTEM OVERVIEW</div>
            <div style={{ display: 'flex', padding: '8px 12px', gap: '15px', justifyContent: 'space-between', alignItems: 'center', backgroundColor: '#f1f0e6' }}>
              {/* CPU Usage progress bar */}
              <div style={{ display: 'flex', flexDirection: 'column', width: '90px' }}>
                <span style={{ fontSize: '10px', fontWeight: 'bold' }}>⚙️ CPU Usage</span>
                <span style={{ fontSize: '16px', fontWeight: 'bold', color: 'green', margin: '2px 0' }}>
                  {state.schedulerInfo.cpuUtilization}%
                </span>
                <div style={{ border: '1px solid #777', height: '14px', width: '100%', backgroundColor: '#fff', overflow: 'hidden', display: 'flex' }}>
                  <div style={{ width: `${state.schedulerInfo.cpuUtilization}%`, backgroundColor: 'var(--status-ok)', height: '100%' }}></div>
                </div>
              </div>
              
              {/* Memory Usage progress bar */}
              <div style={{ display: 'flex', flexDirection: 'column', width: '130px' }}>
                <span style={{ fontSize: '10px', fontWeight: 'bold' }}>💾 Memory Usage</span>
                <span style={{ fontSize: '11px', fontWeight: 'bold', margin: '2px 0' }}>
                  <span style={{ color: 'orange' }}>{usedRAM}</span> / 4096 KB
                </span>
                <div style={{ display: 'flex', alignItems: 'center', gap: '6px' }}>
                  <div style={{ border: '1px solid #777', height: '14px', flex: 1, backgroundColor: '#fff', overflow: 'hidden', display: 'flex' }}>
                    <div style={{ width: `${Math.round((usedRAM * 100) / 4096)}%`, backgroundColor: 'orange', height: '100%' }}></div>
                  </div>
                  <span style={{ fontSize: '10px', fontWeight: 'bold' }}>{Math.round((usedRAM * 100) / 4096)}%</span>
                </div>
              </div>

              {/* Tick and Switches info fields */}
              <div className="win-inset" style={{ padding: '4px 8px', textAlign: 'center', width: '75px', backgroundColor: '#fff' }}>
                <div style={{ fontSize: '9px', color: '#555' }}>⏱️ System Tick</div>
                <div style={{ fontSize: '13px', fontWeight: 'bold' }}>{state.systemTick}</div>
                <div style={{ fontSize: '9px', color: '#555' }}>Ticks</div>
              </div>

              <div className="win-inset" style={{ padding: '4px 8px', textAlign: 'center', width: '90px', backgroundColor: '#fff' }}>
                <div style={{ fontSize: '9px', color: '#555' }}>🔄 Context Switches</div>
                <div style={{ fontSize: '13px', fontWeight: 'bold' }}>{state.schedulerInfo.totalSwitches}</div>
                <div style={{ fontSize: '9px', color: '#555' }}>Times</div>
              </div>

              <div className="win-inset" style={{ padding: '4px 8px', textAlign: 'center', width: '80px', backgroundColor: '#fff' }}>
                <div style={{ fontSize: '9px', color: '#555' }}>🕒 Uptime</div>
                <div style={{ fontSize: '12px', fontWeight: 'bold' }}>
                  {Math.floor(state.uptimeSeconds / 3600).toString().padStart(2, '0')}:
                  {Math.floor((state.uptimeSeconds % 3600) / 60).toString().padStart(2, '0')}:
                  {Math.floor(state.uptimeSeconds % 60).toString().padStart(2, '0')}
                </div>
                <div style={{ fontSize: '8px', color: '#555' }}>hh:mm:ss</div>
              </div>
            </div>
          </div>

          {/* CPU & MEMORY HISTORY */}
          <div className="win-panel">
            <div className="win-header">CPU & MEMORY HISTORY (Last 50 Ticks)</div>
            <div style={{ display: 'flex', padding: '6px', gap: '8px', backgroundColor: '#f1f0e6', justifyContent: 'space-between' }}>
              
              {/* CPU Line Graph */}
              <div style={{ flex: 1, display: 'flex', flexDirection: 'column' }}>
                <span style={{ fontSize: '10px', fontWeight: 'bold', marginBottom: '2px', textAlign: 'center' }}>CPU USAGE (%)</span>
                <div style={{ border: '2px inset #fff', backgroundColor: '#000', height: '100px', position: 'relative' }}>
                  {/* SVG CPU Chart Plot */}
                  <svg width="100%" height="100%" viewBox="0 0 100 100" preserveAspectRatio="none">
                    <defs>
                      <linearGradient id="cpuGradient" x1="0" y1="0" x2="0" y2="1">
                        <stop offset="0%" stopColor="#39db64" stopOpacity="0.45" />
                        <stop offset="100%" stopColor="#39db64" stopOpacity="0.0" />
                      </linearGradient>
                    </defs>

                    {/* Dotted Grid lines */}
                    <line x1="0" y1="25" x2="100" y2="25" stroke="#164a16" strokeWidth="1" vectorEffect="non-scaling-stroke" strokeDasharray="1,3" />
                    <line x1="0" y1="50" x2="100" y2="50" stroke="#164a16" strokeWidth="1" vectorEffect="non-scaling-stroke" strokeDasharray="1,3" />
                    <line x1="0" y1="75" x2="100" y2="75" stroke="#164a16" strokeWidth="1" vectorEffect="non-scaling-stroke" strokeDasharray="1,3" />
                    <line x1="20" y1="0" x2="20" y2="100" stroke="#164a16" strokeWidth="1" vectorEffect="non-scaling-stroke" strokeDasharray="1,3" />
                    <line x1="40" y1="0" x2="40" y2="100" stroke="#164a16" strokeWidth="1" vectorEffect="non-scaling-stroke" strokeDasharray="1,3" />
                    <line x1="60" y1="0" x2="60" y2="100" stroke="#164a16" strokeWidth="1" vectorEffect="non-scaling-stroke" strokeDasharray="1,3" />
                    <line x1="80" y1="0" x2="80" y2="100" stroke="#164a16" strokeWidth="1" vectorEffect="non-scaling-stroke" strokeDasharray="1,3" />

                    {/* Gradient Area Fill */}
                    {state.runningHistory.cpu.length > 0 && (
                      <path
                        d={`M 0 100 L 0 ${100 - state.runningHistory.cpu[0]} ${state.runningHistory.cpu.map((val, idx) => `L ${(idx / 49) * 100} ${100 - val}`).join(' ')} L 100 100 Z`}
                        fill="url(#cpuGradient)"
                      />
                    )}

                    {/* Main Line Stroke */}
                    <path
                      d={state.runningHistory.cpu.reduce((acc, val, idx) => {
                        const x = (idx / 49) * 100;
                        const y = 100 - val;
                        return `${acc} ${idx === 0 ? 'M' : 'L'} ${x} ${y}`;
                      }, "")}
                      fill="none"
                      stroke="#39db64"
                      strokeWidth="1.5"
                      vectorEffect="non-scaling-stroke"
                      strokeLinejoin="round"
                    />
                  </svg>
                </div>
                <div style={{ display: 'flex', justifyContent: 'space-between', fontSize: '9px', color: '#444', marginTop: '2px' }}>
                  <span>-50</span><span>-40</span><span>-30</span><span>-20</span><span>-10</span><span>0</span>
                </div>
              </div>

              {/* Memory Line Graph */}
              <div style={{ flex: 1, display: 'flex', flexDirection: 'column' }}>
                <span style={{ fontSize: '10px', fontWeight: 'bold', marginBottom: '2px', textAlign: 'center' }}>MEMORY USAGE (%)</span>
                <div style={{ border: '2px inset #fff', backgroundColor: '#000', height: '100px', position: 'relative' }}>
                  {/* SVG Memory Chart Plot */}
                  <svg width="100%" height="100%" viewBox="0 0 100 100" preserveAspectRatio="none">
                    <defs>
                      <linearGradient id="memGradient" x1="0" y1="0" x2="0" y2="1">
                        <stop offset="0%" stopColor="#f1e05a" stopOpacity="0.45" />
                        <stop offset="100%" stopColor="#f1e05a" stopOpacity="0.0" />
                      </linearGradient>
                    </defs>

                    {/* Dotted Grid lines */}
                    <line x1="0" y1="25" x2="100" y2="25" stroke="#4a4516" strokeWidth="1" vectorEffect="non-scaling-stroke" strokeDasharray="1,3" />
                    <line x1="0" y1="50" x2="100" y2="50" stroke="#4a4516" strokeWidth="1" vectorEffect="non-scaling-stroke" strokeDasharray="1,3" />
                    <line x1="0" y1="75" x2="100" y2="75" stroke="#4a4516" strokeWidth="1" vectorEffect="non-scaling-stroke" strokeDasharray="1,3" />
                    <line x1="20" y1="0" x2="20" y2="100" stroke="#4a4516" strokeWidth="1" vectorEffect="non-scaling-stroke" strokeDasharray="1,3" />
                    <line x1="40" y1="0" x2="40" y2="100" stroke="#4a4516" strokeWidth="1" vectorEffect="non-scaling-stroke" strokeDasharray="1,3" />
                    <line x1="60" y1="0" x2="60" y2="100" stroke="#4a4516" strokeWidth="1" vectorEffect="non-scaling-stroke" strokeDasharray="1,3" />
                    <line x1="80" y1="0" x2="80" y2="100" stroke="#4a4516" strokeWidth="1" vectorEffect="non-scaling-stroke" strokeDasharray="1,3" />

                    {/* Gradient Area Fill */}
                    {state.runningHistory.memory.length > 0 && (
                      <path
                        d={`M 0 100 L 0 ${100 - state.runningHistory.memory[0]} ${state.runningHistory.memory.map((val, idx) => `L ${(idx / 49) * 100} ${100 - val}`).join(' ')} L 100 100 Z`}
                        fill="url(#memGradient)"
                      />
                    )}

                    {/* Main Line Stroke */}
                    <path
                      d={state.runningHistory.memory.reduce((acc, val, idx) => {
                        const x = (idx / 49) * 100;
                        const y = 100 - val;
                        return `${acc} ${idx === 0 ? 'M' : 'L'} ${x} ${y}`;
                      }, "")}
                      fill="none"
                      stroke="#f1e05a"
                      strokeWidth="1.5"
                      vectorEffect="non-scaling-stroke"
                      strokeLinejoin="round"
                    />
                  </svg>
                </div>
                <div style={{ display: 'flex', justifyContent: 'space-between', fontSize: '9px', color: '#444', marginTop: '2px' }}>
                  <span>-50</span><span>-40</span><span>-30</span><span>-20</span><span>-10</span><span>0</span>
                </div>
              </div>
            </div>

            {/* CPU SCHEDULER GANTT CHART */}
            <div style={{ marginTop: '8px', borderTop: '1px solid #808080', paddingTop: '8px', display: 'flex', flexDirection: 'column' }}>
              <span style={{ fontSize: '10px', fontWeight: 'bold', marginBottom: '4px', textAlign: 'center' }}>CPU SCHEDULER GANTT TIMELINE (Last 28 Ticks)</span>
              <div style={{ display: 'flex', gap: '2px', border: '2px inset #fff', backgroundColor: '#808080', padding: '2px', height: '24px', alignItems: 'center', overflow: 'hidden' }}>
                {ganttHistory.length === 0 ? (
                  <div style={{ fontSize: '9px', color: '#fff', paddingLeft: '4px', fontStyle: 'italic' }}>Timeline empty. Add processes and run simulation...</div>
                ) : (
                  ganttHistory.map((item, idx) => {
                    let color = '#d4d4d4';
                    let textColor = '#000';
                    if (item.name !== 'Idle') {
                      const colors = ['#000080', '#008000', '#800080', '#800000', '#008080', '#808000'];
                      const idxColor = (item.pid || 0) % colors.length;
                      color = colors[idxColor];
                      textColor = '#fff';
                    }
                    return (
                      <div
                        key={idx}
                        title={`Tick ${item.tick}: PID ${item.pid || 'Idle'} (${item.name})`}
                        style={{
                          flex: '1',
                          height: '100%',
                          backgroundColor: color,
                          color: textColor,
                          display: 'flex',
                          alignItems: 'center',
                          justifyContent: 'center',
                          fontSize: '8px',
                          fontWeight: 'bold',
                          minWidth: '15px',
                          overflow: 'hidden',
                          textOverflow: 'ellipsis',
                          whiteSpace: 'nowrap',
                          border: '1px solid #fff'
                        }}
                      >
                        {item.name[0]}
                      </div>
                    );
                  })
                )}
              </div>
              {/* Legend bar */}
              <div style={{ display: 'flex', gap: '8px', justifyContent: 'center', marginTop: '4px', fontSize: '8px', flexWrap: 'wrap' }}>
                <span style={{ display: 'flex', alignItems: 'center', gap: '3px' }}>
                  <span style={{ width: '8px', height: '8px', backgroundColor: '#d4d4d4', border: '1px solid #777', display: 'inline-block' }}></span> Idle
                </span>
                {Array.from(new Set(ganttHistory.filter(h => h.name !== 'Idle').map(h => JSON.stringify({ name: h.name, pid: h.pid })))).map((jsonStr, idx) => {
                  const item = JSON.parse(jsonStr);
                  const colors = ['#000080', '#008000', '#800080', '#800000', '#008080', '#808000'];
                  const color = colors[(item.pid || 0) % colors.length];
                  return (
                    <span key={idx} style={{ display: 'flex', alignItems: 'center', gap: '3px' }}>
                      <span style={{ width: '8px', height: '8px', backgroundColor: color, border: '1px solid #fff', display: 'inline-block' }}></span> {item.name}
                    </span>
                  );
                })}
              </div>
            </div>
          </div>

          {/* QUEUES GRID (Running Process, Ready Queue, Waiting Queue, Blocked Queue) */}
          <div style={{ display: 'flex', gap: '6px' }}>
            
            {/* RUNNING PROCESS */}
            <div className="win-panel" style={{ flex: 1.1, display: 'flex', flexDirection: 'column' }}>
              <div className="win-header">RUNNING PROCESS</div>
              <div className="win-inset" style={{ flex: 1, padding: '6px', fontSize: '10px', backgroundColor: '#fff' }}>
                {runningProcess ? (
                  <div style={{ display: 'flex', flexDirection: 'column', gap: '4px' }}>
                    <div style={{ fontWeight: 'bold', color: 'green', fontSize: '11px' }}>
                      🟢 {runningProcess.name} (PID: {runningProcess.pid})
                    </div>
                    <div>Priority: {runningProcess.priority}</div>
                    <div>Burst Left: {runningProcess.burstLeft}</div>
                    <div>Exec Time: {runningProcess.exec}</div>
                    <div style={{ marginTop: '2px' }}>
                      <div>Progress:</div>
                      <div style={{ border: '1px solid #777', height: '10px', backgroundColor: '#ddd', overflow: 'hidden', marginTop: '1px' }}>
                        <div style={{
                          width: `${Math.round(((runningProcess.burst - runningProcess.burstLeft) * 100) / runningProcess.burst)}%`,
                          backgroundColor: 'var(--status-ok)',
                          height: '100%'
                        }}></div>
                      </div>
                    </div>
                  </div>
                ) : (
                  <span style={{ color: '#888', fontStyle: 'italic' }}>System Idle</span>
                )}
              </div>
            </div>

            {/* READY QUEUE */}
            <div className="win-panel" style={{ flex: 1.1, display: 'flex', flexDirection: 'column' }}>
              <div className="win-header">READY QUEUE</div>
              <div className="win-inset" style={{ flex: 1, padding: '6px', display: 'flex', backgroundColor: '#fff' }}>
                <div style={{ flex: 1.3, fontSize: '10px', display: 'flex', flexDirection: 'column', gap: '4px' }}>
                  {state.processes.filter(p => p.state === 'READY').slice(0, 3).map((p, idx) => (
                    <div key={p.pid} style={{ whiteSpace: 'nowrap' }}>
                      {idx + 1}. {p.name} ({p.pid})
                    </div>
                  ))}
                  {state.processes.filter(p => p.state === 'READY').length === 0 && (
                    <span style={{ color: '#888', fontStyle: 'italic' }}>Queue Empty</span>
                  )}
                </div>
                {/* Vertical visual stack of green blocks */}
                <div style={{ width: '12px', display: 'flex', flexDirection: 'column-reverse', gap: '2px', borderLeft: '1px solid #ccc', paddingLeft: '4px' }}>
                  {state.processes.filter(p => p.state === 'READY').map((p) => (
                    <div key={p.pid} style={{ width: '8px', height: '8px', backgroundColor: 'var(--status-ok)', border: '1px solid #228b22' }} title={`${p.name} (PID: ${p.pid})`}></div>
                  ))}
                </div>
              </div>
            </div>

            {/* WAITING QUEUE */}
            <div className="win-panel" style={{ flex: 1, display: 'flex', flexDirection: 'column' }}>
              <div className="win-header">WAITING QUEUE</div>
              <div className="win-inset" style={{ flex: 1, padding: '6px', fontSize: '10px', backgroundColor: '#fff', display: 'flex', flexDirection: 'column', gap: '4px' }}>
                {state.processes.filter(p => p.state === 'WAITING').map((p, idx) => (
                  <div key={p.pid} style={{ color: 'blue' }}>
                    {idx + 1}. {p.name} ({p.pid})
                    <div style={{ fontSize: '8px', color: '#666', paddingLeft: '8px' }}>({p.waitReason || 'Wait'})</div>
                  </div>
                ))}
                {state.processes.filter(p => p.state === 'WAITING').length === 0 && (
                  <span style={{ color: '#888', fontStyle: 'italic' }}>None</span>
                )}
              </div>
            </div>

            {/* BLOCKED QUEUE */}
            <div className="win-panel" style={{ flex: 0.8, display: 'flex', flexDirection: 'column' }}>
              <div className="win-header">BLOCKED QUEUE</div>
              <div className="win-inset" style={{ flex: 1, padding: '6px', fontSize: '10px', backgroundColor: '#fff', color: '#888', fontStyle: 'italic' }}>
                {state.processes.filter(p => p.state === 'BLOCKED').map((p, idx) => (
                  <div key={p.pid} style={{ color: 'red' }}>
                    {idx + 1}. {p.name} ({p.pid})
                  </div>
                ))}
                {state.processes.filter(p => p.state === 'BLOCKED').length === 0 && (
                  <span>None</span>
                )}
              </div>
            </div>

          </div>

          {/* SYSTEM NOTIFICATIONS, SCHEDULER INFO, RESOURCE ALLOCATION */}
          <div style={{ display: 'flex', gap: '6px' }}>
            
            {/* SYSTEM NOTIFICATIONS */}
            <div className="win-panel" style={{ flex: 1.1, display: 'flex', flexDirection: 'column' }}>
              <div className="win-header">SYSTEM NOTIFICATIONS</div>
              <div className="win-inset" style={{ flex: 1, padding: '6px', fontSize: '9px', backgroundColor: '#fff', display: 'flex', flexDirection: 'column', gap: '3px' }}>
                <div style={{ display: 'flex', alignItems: 'center', gap: '4px' }}>
                  <input type="checkbox" checked={state.notifications.processCreated} readOnly style={{ width: '10px', height: '10px' }} />
                  <span style={{ whiteSpace: 'nowrap' }}>Process Created: {lastLogProcess ? lastLogProcess.message.split('Created process ')[1] : 'None'}</span>
                </div>
                <div style={{ display: 'flex', alignItems: 'center', gap: '4px' }}>
                  <input type="checkbox" checked={state.notifications.memoryAllocated} readOnly style={{ width: '10px', height: '10px' }} />
                  <span style={{ whiteSpace: 'nowrap' }}>Memory Allocated: {lastLogMemory ? lastLogMemory.message.split('Allocated ')[1] : 'None'}</span>
                </div>
                <div style={{ display: 'flex', alignItems: 'center', gap: '4px' }}>
                  <input type="checkbox" checked={state.notifications.contextSwitch} readOnly style={{ width: '10px', height: '10px' }} />
                  <span style={{ whiteSpace: 'nowrap' }}>Context Switch: {lastLogScheduler ? lastLogScheduler.message.split('Context Switch: ')[1]?.substring(0, 16) + '...' : 'None'}</span>
                </div>
                <div style={{ display: 'flex', alignItems: 'center', gap: '4px' }}>
                  <input type="checkbox" checked={true} readOnly style={{ width: '10px', height: '10px' }} />
                  <span>[CPU] Tick: {state.systemTick}</span>
                </div>
                <div style={{ display: 'flex', alignItems: 'center', gap: '4px' }}>
                  <input type="checkbox" checked={state.notifications.allServicesNormal} readOnly style={{ width: '10px', height: '10px' }} />
                  <span>All Services Normal</span>
                </div>
              </div>
            </div>

            {/* SCHEDULER INFO */}
            <div className="win-panel" style={{ flex: 1, display: 'flex', flexDirection: 'column' }}>
              <div className="win-header">SCHEDULER INFO</div>
              <div className="win-inset" style={{ flex: 1, padding: '4px', fontSize: '9px', backgroundColor: '#fff' }}>
                <table style={{ width: '100%', borderCollapse: 'collapse' }}>
                  <tbody>
                    <tr>
                      <td style={{ padding: '2px', color: '#666', border: 'none' }}>Algorithm</td>
                      <td style={{ padding: '2px', fontWeight: 'bold', border: 'none', textAlign: 'right' }}>{state.schedulerInfo.algorithm}</td>
                    </tr>
                    <tr>
                      <td style={{ padding: '2px', color: '#666', border: 'none' }}>Quantum</td>
                      <td style={{ padding: '2px', fontWeight: 'bold', border: 'none', textAlign: 'right' }}>{state.schedulerInfo.quantum}</td>
                    </tr>
                    <tr>
                      <td style={{ padding: '2px', color: '#666', border: 'none' }}>Total Switches</td>
                      <td style={{ padding: '2px', fontWeight: 'bold', border: 'none', textAlign: 'right' }}>{state.schedulerInfo.totalSwitches}</td>
                    </tr>
                    <tr>
                      <td style={{ padding: '2px', color: '#666', border: 'none' }}>Avg Wait Time</td>
                      <td style={{ padding: '2px', fontWeight: 'bold', border: 'none', textAlign: 'right' }}>{state.schedulerInfo.avgWaitTime} ms</td>
                    </tr>
                    <tr>
                      <td style={{ padding: '2px', color: '#666', border: 'none' }}>CPU Util.</td>
                      <td style={{ padding: '2px', fontWeight: 'bold', border: 'none', textAlign: 'right', color: 'green' }}>{state.schedulerInfo.cpuUtilization}%</td>
                    </tr>
                  </tbody>
                </table>
              </div>
            </div>

            {/* RESOURCE ALLOCATION */}
            <div className="win-panel" style={{ flex: 1.1, display: 'flex', flexDirection: 'column' }}>
              <div className="win-header">RESOURCE ALLOCATION</div>
              <div className="win-inset" style={{ flex: 1, padding: '4px', fontSize: '9px', backgroundColor: '#fff' }}>
                <table style={{ width: '100%', borderCollapse: 'collapse' }}>
                  <tbody>
                    <tr>
                      <td style={{ padding: '2px', color: '#666', border: 'none' }}>CPU Core</td>
                      <td style={{ padding: '2px', fontWeight: 'bold', border: 'none', textAlign: 'right', color: state.resources.cpuCore === 'Idle' ? '#999' : 'green' }}>
                        {state.resources.cpuCore.substring(0, 16)}
                      </td>
                    </tr>
                    <tr>
                      <td style={{ padding: '2px', color: '#666', border: 'none' }}>Printer</td>
                      <td style={{ padding: '2px', fontWeight: 'bold', border: 'none', textAlign: 'right', color: state.resources.printer === 'Idle' ? '#999' : 'blue' }}>
                        {state.resources.printer.substring(0, 16)}
                      </td>
                    </tr>
                    <tr>
                      <td style={{ padding: '2px', color: '#666', border: 'none' }}>Disk</td>
                      <td style={{ padding: '2px', fontWeight: 'bold', border: 'none', textAlign: 'right', color: state.resources.disk === 'Idle' ? '#999' : 'orange' }}>
                        {state.resources.disk.substring(0, 16)}
                      </td>
                    </tr>
                    <tr>
                      <td style={{ padding: '2px', color: '#666', border: 'none' }}>Network</td>
                      <td style={{ padding: '2px', fontWeight: 'bold', border: 'none', textAlign: 'right', color: state.resources.network === 'Idle' ? '#999' : 'purple' }}>
                        {state.resources.network.substring(0, 16)}
                      </td>
                    </tr>
                    <tr>
                      <td style={{ padding: '2px', color: '#666', border: 'none' }}>Scanner</td>
                      <td style={{ padding: '2px', fontWeight: 'bold', border: 'none', textAlign: 'right', color: state.resources.scanner === 'Idle' ? '#999' : '#000' }}>
                        {state.resources.scanner.substring(0, 16)}
                      </td>
                    </tr>
                  </tbody>
                </table>
              </div>
            </div>

          </div>

        </div>

        {/* RIGHT COLUMN: Process Table, Segmented Memory map, Logs (width 435px) */}
        <div style={{ flex: 1, display: 'flex', flexDirection: 'column', gap: '6px', flexShrink: 0, minWidth: '400px' }}>
          
          {/* PROCESS TABLE */}
          <div className="win-panel" style={{ flex: 1, minHeight: '180px', display: 'flex', flexDirection: 'column' }}>
            <div className="win-header">PROCESS TABLE</div>
            <div className="win-inset" style={{ flex: 1, overflow: 'auto', backgroundColor: '#fff' }}>
              <table className="win-table">
                <thead>
                  <tr>
                    <th>PID</th>
                    <th>Name</th>
                    <th>State</th>
                    <th>Pri</th>
                    <th>Burst</th>
                    <th>Left</th>
                    <th>Memory</th>
                    <th>Wait</th>
                    <th>Exec</th>
                    <th>Resp</th>
                  </tr>
                </thead>
                <tbody>
                  {state.processes.map((p) => (
                    <tr
                      key={p.pid}
                      onClick={() => setSelectedProcessPid(p.pid)}
                      className={selectedProcessPid === p.pid ? 'selected' : ''}
                    >
                      <td>{p.pid}</td>
                      <td style={{ fontWeight: 'bold' }}>{p.name}</td>
                      <td style={{
                        color: p.state === 'RUNNING' ? 'green' : p.state === 'READY' ? 'orange' : p.state === 'WAITING' ? 'blue' : '#888',
                        fontWeight: 'bold'
                      }}>
                        {p.state}
                      </td>
                      <td>{p.priority}</td>
                      <td>{p.burst}</td>
                      <td>{p.burstLeft}</td>
                      <td>{p.memory} KB</td>
                      <td>{p.wait}</td>
                      <td>{p.exec}</td>
                      <td>{p.resp}</td>
                    </tr>
                  ))}
                  {state.processes.length === 0 && (
                    <tr>
                      <td colSpan={10} style={{ textAlign: 'center', color: '#999', fontStyle: 'italic', padding: '10px' }}>
                        No active processes in simulation.
                      </td>
                    </tr>
                  )}
                </tbody>
              </table>
            </div>
          </div>

          {/* SEGMENTED MEMORY MAP */}
          <div className="win-panel" style={{ display: 'flex', flexDirection: 'column' }}>
            <div className="win-header">SEGMENTED MEMORY MAP (4096 KB)</div>
            <div style={{ padding: '6px', backgroundColor: '#f1f0e6', fontSize: '9px' }}>
              {/* Memory distribution block bar */}
              <div style={{
                height: '18px',
                border: '1px solid #777',
                backgroundColor: '#ccc',
                display: 'flex',
                overflow: 'hidden',
                width: '100%',
                boxShadow: 'inset 1px 1px 1px #333'
              }}>
                {state.memoryMap.map((block, idx) => {
                  const pct = (block.size / 4096) * 100;
                  
                  // Color codes
                  let bgColor = '#888'; // Free space
                  if (block.allocated) {
                    const proc = state.processes.find(p => p.pid === block.pid);
                    if (proc && proc.state === 'RUNNING') {
                      bgColor = 'var(--status-ok)'; // Green for active process space
                    } else {
                      bgColor = '#f1e05a'; // Yellow for allocated inactive process space
                    }
                  }
                  
                  return (
                    <div
                      key={idx}
                      style={{
                        width: `${pct}%`,
                        backgroundColor: bgColor,
                        height: '100%',
                        borderRight: '1px solid #666',
                        display: 'flex',
                        alignItems: 'center',
                        justifyContent: 'center',
                        color: block.allocated ? '#000' : '#fff',
                        fontWeight: 'bold',
                        fontSize: '8px'
                      }}
                      title={block.allocated ? `PID ${block.pid}: ${block.size} KB` : `Free: ${block.size} KB`}
                    >
                      {block.allocated ? `P:${block.pid}` : ''}
                    </div>
                  );
                })}
              </div>

              {/* Legends details */}
              <div style={{ display: 'flex', justifyContent: 'space-between', margin: '4px 0 6px 0', padding: '0 2px' }}>
                <span style={{ display: 'inline-flex', alignItems: 'center', gap: '3px' }}>
                  <span style={{ width: '8px', height: '8px', backgroundColor: 'var(--status-ok)', border: '1px solid #228b22' }}></span>
                  Used ({usedRAM} KB)
                </span>
                <span style={{ display: 'inline-flex', alignItems: 'center', gap: '3px' }}>
                  <span style={{ width: '8px', height: '8px', backgroundColor: '#f1e05a', border: '1px solid #b8a31e' }}></span>
                  Allocated (Additional) (0 KB)
                </span>
                <span style={{ display: 'inline-flex', alignItems: 'center', gap: '3px' }}>
                  <span style={{ width: '8px', height: '8px', backgroundColor: '#888', border: '1px solid #444' }}></span>
                  Free ({freeRAM} KB)
                </span>
              </div>

              {/* Process allocation details listing grid */}
              <div style={{ display: 'grid', gridTemplateColumns: '1fr 1fr', gap: '2px', borderTop: '1px solid #ccc', paddingTop: '4px' }}>
                {state.processes.filter(p => p.state !== 'TERMINATED').map((p) => (
                  <div key={p.pid} style={{ display: 'flex', justifyContent: 'space-between', padding: '1px 4px' }}>
                    <span style={{ color: p.state === 'RUNNING' ? 'green' : 'black', fontWeight: p.state === 'RUNNING' ? 'bold' : 'normal' }}>
                      ■ {p.name} (PID: {p.pid})
                    </span>
                    <span style={{ fontWeight: 'bold' }}>{p.memory} KB</span>
                  </div>
                ))}
                <div style={{ display: 'flex', justifyContent: 'space-between', padding: '1px 4px', gridColumn: 'span 2', color: '#555', borderTop: '1px dotted #ccc' }}>
                  <span>🆓 Free Memory</span>
                  <span style={{ fontWeight: 'bold' }}>{freeRAM} KB</span>
                </div>
              </div>

            </div>
          </div>

          {/* SYSTEM LOGS */}
          <div className="win-panel" style={{ height: '140px', display: 'flex', flexDirection: 'column' }}>
            <div className="win-header">SYSTEM LOGS (Latest 10)</div>
            <div className="win-inset" style={{
              flex: 1,
              overflowY: 'auto',
              backgroundColor: '#fff',
              padding: '4px 6px',
              fontFamily: '"Share Tech Mono", "Courier New", monospace',
              fontSize: '10px'
            }}>
              {state.logs.slice(-10).map((log, idx) => (
                <div key={idx} style={{
                  lineHeight: '1.4',
                  whiteSpace: 'nowrap',
                  color: log.severity === 'ERROR' ? 'red' : log.severity === 'WARNING' ? 'orange' : 'black'
                }}>
                  <span style={{ color: '#777' }}>[{log.timeStr}]</span>{' '}
                  <span style={{ color: 'blue', fontWeight: 'bold' }}>[{log.module}]</span>{' '}
                  <span>{log.message}</span>
                </div>
              ))}
            </div>
          </div>

        </div>

      </div>

      {/* Splitter Resizer Handle */}
      <div 
        onMouseDown={handleMouseDown}
        style={{
          height: '5px',
          cursor: 'ns-resize',
          backgroundColor: 'var(--win-bg)',
          borderTop: '1px solid var(--win-border-light)',
          borderBottom: '1px solid var(--win-border-shadow)',
          width: '100%',
          zIndex: 10
        }}
      />

      {/* 6. Active Interactive System Terminal */}
      <div className="win-panel" style={{ padding: '2px', borderTop: 'none' }}>
        <div style={{
          backgroundColor: '#000080',
          color: '#ffffff',
          fontWeight: 'bold',
          fontSize: '11px',
          padding: '2px 8px',
          display: 'flex',
          justifyContent: 'space-between'
        }}>
          <span>SYSTEM TERMINAL</span>
          <span style={{ fontSize: '10px' }}>
            [F1] Help | [F2] Clear Terminal | [F3] Kill Process | [F4] Memory Map | [F5] Process Table | [F6] Logs
          </span>
        </div>
        
        {/* Monospace Black Shell Window */}
        <div
          onClick={focusTerminal}
          style={{
            backgroundColor: '#000000',
            color: '#c9d1d9',
            fontFamily: '"Share Tech Mono", "Courier New", monospace',
            fontSize: '12px',
            height: `${terminalHeight}px`,
            overflowY: 'auto',
            padding: '6px 10px',
            cursor: 'text'
          }}
        >
          {consoleLines.map((line, idx) => (
            <div key={idx} style={{ minHeight: '14px', whiteSpace: 'pre-wrap' }}>
              {line.startsWith('admin@nexusos:') ? (
                (() => {
                  const parts = line.split('admin@nexusos:')[1].split('$ ');
                  const path = parts[0];
                  const cmdText = parts.slice(1).join('$ ');
                  return (
                    <span>
                      <span style={{ color: '#58a6ff' }}>admin@nexusos</span>
                      <span style={{ color: '#c9d1d9' }}>:</span>
                      <span style={{ color: '#39db64' }}>{path}</span>
                      <span style={{ color: '#c9d1d9' }}>$ </span>
                      <span style={{ color: '#ffffff' }}>{cmdText}</span>
                    </span>
                  );
                })()
              ) : (
                line
              )}
            </div>
          ))}
          
          {/* Current typing line */}
          <form onSubmit={handleTerminalSubmit} style={{ display: 'flex', alignItems: 'center', marginTop: '2px' }}>
            <span style={{ color: '#58a6ff' }}>admin@nexusos</span>
            <span style={{ color: '#c9d1d9' }}>:</span>
            <span style={{ color: '#39db64' }}>{state.shellCwd}</span>
            <span style={{ color: '#c9d1d9' }}>$ &nbsp;</span>
            <input
              ref={terminalInputRef}
              type="text"
              value={terminalInput}
              onChange={(e) => setTerminalInput(e.target.value)}
              onKeyDown={handleTerminalKeyDown}
              style={{
                backgroundColor: 'transparent',
                border: 'none',
                outline: 'none',
                color: '#ffffff',
                fontFamily: '"Share Tech Mono", "Courier New", monospace',
                fontSize: '12px',
                flex: 1,
                caretColor: '#39db64'
              }}
              autoFocus
            />
          </form>
          <div ref={consoleEndRef} />
        </div>
      </div>

      {/* 7. Bottom Gray Statusbar Panel */}
      <div style={{
        display: 'flex',
        backgroundColor: 'var(--win-bg)',
        borderTop: '2px solid var(--win-border-light)',
        padding: '2px',
        fontSize: '10px',
        justifyContent: 'space-between',
        alignItems: 'center'
      }}>
        <div style={{ borderRight: '1px solid var(--win-border-dark)', padding: '0 8px', width: '80px' }}>Ready</div>
        <div style={{ flex: 1, padding: '0 8px', borderRight: '1px solid var(--win-border-dark)' }}>NexusOS - Modern React OS Simulator</div>
        <div style={{ padding: '0 8px', width: '150px', textAlign: 'right' }}>Press F1 for Help</div>
      </div>

      {/* Modal Dialog */}
      {modal.isOpen && (
        <div className="win-modal-backdrop" onClick={() => setModal(prev => ({ ...prev, isOpen: false }))}>
          <div className="win-modal" onClick={(e) => e.stopPropagation()}>
            <div className="win-modal-titlebar">
              <span>{modal.title}</span>
              <button className="win-titlebar-btn" aria-label="Close" onClick={() => setModal(prev => ({ ...prev, isOpen: false }))}>
                <svg width="8" height="7" viewBox="0 0 8 7" fill="none" xmlns="http://www.w3.org/2000/svg">
                  <path fillRule="evenodd" clipRule="evenodd" d="M0 0h2v1h1v1h2V1h1V0h2v1H7v1H6v1H5v1h1v1h1v1h1v1H6V6H5V5H3v1H2v1H0V6h1V5h1V4h1V3H2V2H1V1H0V0z" fill="currentColor"/>
                </svg>
              </button>
            </div>
            <div className="win-modal-body">
              <div className="win-modal-icon">
                {modal.type === 'help' && '⚙️'}
                {modal.type === 'version' && 'ℹ️'}
                {modal.type === 'about' && '💻'}
              </div>
              <div className="win-modal-text">
                {modal.message}
              </div>
            </div>
            <div className="win-modal-footer">
              <button className="win-btn" onClick={() => setModal(prev => ({ ...prev, isOpen: false }))} style={{ minWidth: '75px', fontWeight: 'bold' }}>OK</button>
            </div>
          </div>
        </div>
      )}

    </div>
  );
}

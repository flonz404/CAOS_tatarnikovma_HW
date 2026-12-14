from pathlib import Path
import socket, subprocess, time, sys, re, signal
root = Path(__file__).resolve().parent.parent
folder = root / 'results'
bin_dir = root / 'build' / 'bin'
folder.mkdir(exist_ok=True)

def check(name, data, observers=1, late=False, disconnect=False):
    with socket.socket(socket.AF_INET, socket.SOCK_DGRAM) as probe:
        probe.bind(('127.0.0.1', 0))
        port = probe.getsockname()[1]
    path = folder / name
    path.mkdir(exist_ok=True)
    files = []
    processes = []
    def start(program, label, *args):
        output = open(path / (label + '.txt'), 'w')
        files.append(output)
        process = subprocess.Popen([str(bin_dir / program), '127.0.0.1', str(port), *map(str, args)],
                                   stdin=subprocess.PIPE if program == 'hotel_server' else subprocess.DEVNULL,
                                   stdout=output, stderr=subprocess.STDOUT)
        processes.append(process)
        return process
    def until(label, phrase, timeout=10):
        end = time.monotonic() + timeout
        while time.monotonic() < end:
            if phrase in (path / (label + '.txt')).read_text(): return
            if processes[0].poll() is not None: break
            time.sleep(.02)
        raise AssertionError((label, phrase, (path / (label + '.txt')).read_text()))
    try:
        server = start('hotel_server', 'server', 10)
        server.stdin.write(('\n'.join(map(str, data)) + '\n').encode()); server.stdin.close()
        until('server', 'Сервер готов:')
        for i in range(observers):
            start('hotel_observer', 'observer' + str(i))
            until('observer' + str(i), 'Новые события:')
        for i in range(1, data[1] + 1): start('hotel_client', 'client' + str(i), i)
        if late:
            until('server', 'номер 1 освобождён', 20)
            start('hotel_observer', 'late')
            until('late', 'Новые события:')
        if disconnect:
            processes[1].send_signal(signal.SIGTERM)
        for process in processes:
            process.wait(timeout=45)
        assert server.returncode == 0, (path / 'server.txt').read_text()
        for i, process in enumerate(processes[1:], 1):
            if disconnect and i == 1: assert process.returncode == 143
            else: assert process.returncode == 0, (path / ('observer' + str(i-1) + '.txt')).read_text() if i <= observers else name
        output = (path / 'server.txt').read_text()
        assert output.count('Подключился клиент ') == data[1]
        for i in range(1, data[1] + 1):
            text = (path / ('client' + str(i) + '.txt')).read_text()
            assert 'выехал' in text or 'не принят' in text, text
        for i in range(observers):
            if disconnect and i == 0: continue
            text = (path / ('observer' + str(i) + '.txt')).read_text()
            assert 'Моделирование завершено' in text and 'Новые события:' in text
        if late:
            text = (path / 'late.txt').read_text()
            assert 'Состояние гостиницы на сутках' in text and 'Моделирование завершено' in text
        print('OK', name, flush=True)
    finally:
        for process in processes:
            if process.poll() is None: process.kill()
            process.wait()
        for file in files: file.close()

check('one_room', [1,3,1,1,3,0,3,1,1], 2)
check('same_arrival', [1,3,0,0,1,0,1,2,1], 3)
check('late_observer', [1,3,0,0,1,1,1,1,1], 2, True, True)
check('max_rooms', [100,100,0,0,1,0] + [1]*100, 2)
check('late_guests', [1,2,10,10,3,0,1,1], 2)
check('many_observers', [2,5,0,0,1,0,1,2,1,2,1], 10)

"""Build portable services with a native C++ compiler; no serial device access."""
import argparse,pathlib,subprocess,sys
root=pathlib.Path(__file__).resolve().parents[1]
p=argparse.ArgumentParser();p.add_argument('--cxx');p.add_argument('--json-include',type=pathlib.Path);args=p.parse_args()
out=root/'.work/tests';out.mkdir(parents=True,exist_ok=True)
cxx=[args.cxx] if args.cxx else [sys.executable,'-m','ziglang','c++']
cc=[args.cxx.replace('g++','gcc').replace('clang++','clang')] if args.cxx else [sys.executable,'-m','ziglang','cc']
inc=[f'-I{root / d}' for d in ('firmware/include','third_party/dragon','third_party/opendroneid/src')]
obj=out/'opendroneid.o'
subprocess.run(cc+['-std=c11','-O1','-DODID_DISABLE_PRINTF']+inc+['-c',str(root/'third_party/opendroneid/src/opendroneid.c'),'-o',str(obj)],check=True)
exe=out/('core_test.exe' if sys.platform=='win32' else 'core_test')
sources=[str(root/'firmware/src'/s) for s in ('phone_memory.cpp','mms_format.cpp','sms_inbox.cpp','wallpaper.cpp','csi_motion.cpp','security_menu.cpp','contacts.cpp','battery_state.cpp','rtttl.cpp','device_controls.cpp','phone_core.cpp','recon_core.cpp','scan_profiles.cpp','eapol_tracker.cpp','network_format.cpp','list_format.cpp','capture_format.cpp','vendor_db.cpp','lab_format.cpp','attack_frames.cpp','ir_format.cpp')]
subprocess.run(cxx+['-std=c++17','-O1','-Wall','-Wextra','-UNDEBUG']+inc+sources+[str(root/'tests/core_test.cpp'),str(obj),'-o',str(exe)],check=True)
subprocess.run([str(exe)],check=True)
band_exe=out/('band_test.exe' if sys.platform=='win32' else 'band_test')
subprocess.run(cxx+['-std=c++17','-O1','-Wall','-Wextra','-UNDEBUG']+inc+[str(root/'firmware/src/band_core.cpp'),str(root/'tests/band_test.cpp'),'-o',str(band_exe)],check=True)
subprocess.run([str(band_exe)],check=True)

phone_exe=out/('phone_memory_test.exe' if sys.platform=='win32' else 'phone_memory_test')
subprocess.run(cxx+['-std=c++17','-O1','-Wall','-Wextra','-UNDEBUG']+inc+[str(root/'firmware/src/phone_memory.cpp'),str(root/'tests/phone_memory_test.cpp'),'-o',str(phone_exe)],check=True)
subprocess.run([str(phone_exe)],check=True)

# Exercise the actual SD service with in-memory files and the pinned ArduinoJson headers.
json_include=args.json_include or root/'.pio/libdeps/mp24_sample/ArduinoJson/src'
if not json_include.is_dir():
    raise SystemExit('Install the pinned firmware dependencies first: python -m platformio pkg install -e mp24_sample')
message_exe=out/('message_service_test.exe' if sys.platform=='win32' else 'message_service_test')
subprocess.run(cxx+['-std=c++17','-O1','-Wall','-Wextra','-UNDEBUG',f'-I{root/"tests/message_fakes"}',f'-I{json_include}']+inc+[str(root/'firmware/src'/s) for s in ('phone_memory.cpp','phone_core.cpp','sms_inbox.cpp','mms_format.cpp','message_service.cpp')]+[str(root/'tests/message_service_test.cpp'),'-o',str(message_exe)],check=True)
subprocess.run([str(message_exe)],check=True)
subprocess.run([str(message_exe),'ram'],check=True)

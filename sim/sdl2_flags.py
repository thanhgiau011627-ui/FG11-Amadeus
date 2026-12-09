# Thêm cờ biên dịch/liên kết SDL2 cho env:native, chạy được cả Linux/macOS (sdl2-config) lẫn Windows (MSYS2).
# Windows: cài MSYS2 -> mở "MSYS2 MINGW64" chạy:  pacman -S mingw-w64-x86_64-gcc mingw-w64-x86_64-SDL2
#          rồi thêm C:\msys64\mingw64\bin vào PATH (cần cho gcc lúc build và SDL2.dll lúc chạy).
#          SDL2 ở chỗ khác: đặt biến môi trường SDL2_ROOT (thư mục có include\SDL2 và lib).
Import("env")
import os, shutil, subprocess


def add_mingw_to_path():
    """Windows: gcc/g++ không có trong PATH -> thêm thư mục bin của MSYS2 cho riêng lần build này."""
    if os.name != "nt" or shutil.which("g++"):
        return
    for root in (os.environ.get("SDL2_ROOT"), "C:/msys64/mingw64", "C:/msys64/ucrt64"):
        if root and os.path.isfile(os.path.join(root, "bin", "g++.exe")):
            b = os.path.join(root, "bin").replace("/", "\\")
            env.PrependENVPath("PATH", b)
            print("g++: dung " + b)
            return


add_mingw_to_path()


def copy_dlls_after_build(bin_dir):
    """Windows: chép các DLL cần thiết cạnh program.exe để chạy được mà không cần sửa PATH."""
    names = ["SDL2.dll", "libstdc++-6.dll", "libgcc_s_seh-1.dll", "libwinpthread-1.dll"]

    def copy(target, source, env):
        out = os.path.dirname(str(target[0]))
        for n in names:
            src = os.path.join(bin_dir, n)
            if os.path.isfile(src):
                shutil.copy2(src, out)
                print("copy " + n)
        return None

    env.AddPostAction("$BUILD_DIR/${PROGNAME}${PROGSUFFIX}", copy)


def use_sdl2_config():
    exe = shutil.which("sdl2-config")
    if not exe:
        return False
    try:
        out = subprocess.check_output([exe, "--cflags", "--libs"], universal_newlines=True)
    except Exception:
        return False
    env.MergeFlags(out)
    return True


def use_msys_paths():
    for root in (os.environ.get("SDL2_ROOT"), "C:/msys64/mingw64", "C:/msys64/ucrt64"):
        if root and os.path.isdir(os.path.join(root, "include", "SDL2")):
            env.Append(
                CPPPATH=[os.path.join(root, "include", "SDL2")],
                LIBPATH=[os.path.join(root, "lib")],
                LIBS=["mingw32", "SDL2main", "SDL2"],
            )
            print("SDL2: dung " + root)
            copy_dlls_after_build(os.path.join(root, "bin"))
            return True
    return False


if not (use_sdl2_config() or use_msys_paths()):
    print("LOI: khong tim thay SDL2. Xem huong dan o dau file sim/sdl2_flags.py")
    env.Exit(1)


# Windows: WinStartup.cpp dùng GDI (DIB, UpdateLayeredWindow), registry và cửa sổ -> cần gdi32/user32/advapi32
if os.name == "nt":
    env.Append(LIBS=["gdi32", "user32", "advapi32"])

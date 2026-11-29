# NETSPEED

A lightweight desktop internet speed tester built with **C++17**, **Qt 6
Widgets**, and **libcurl**.

> **Desktop requirement:** NETSPEED is intended for **KDE Plasma desktop
> environments on Linux**. This guide focuses on Fedora KDE. It is not
> an installation guide for Windows, macOS, GNOME, or other desktop
> environments.

## Features

-   Measures download speed in Mbps using Cloudflare's speed-test
    endpoint.
-   Measures upload speed in Mbps using Cloudflare's upload endpoint.
-   Checks ping and reports average latency and jitter using `ping`
    against `1.1.1.1`.
-   Detects the internet provider using `ipinfo.io`.
-   Detects the active network interface using the `ip route` command.
-   Provides a Qt 6 graphical interface with progress indication and
    separate result cards.
-   Runs the network test in a worker thread so the interface remains
    responsive.

## Requirements

-   Fedora Linux with the **KDE Plasma** desktop.
-   A working internet connection.
-   C++ compiler with C++17 support (`g++`).
-   CMake.
-   Qt 6 Widgets development files.
-   libcurl development files.
-   `pkgconf-pkg-config`.
-   `iproute` tools (provides the `ip` command).
-   `iputils` (provides the `ping` command).

## 1. Install dependencies on Fedora KDE

Open **Konsole** and update Fedora:

``` bash
sudo dnf5 upgrade --refresh
```

Install all build and runtime dependencies:

``` bash
sudo dnf5 install gcc-c++ cmake make qt6-qtbase-devel libcurl-devel pkgconf-pkg-config iproute iputils
```

What these packages provide:

  -----------------------------------------------------------------------
  Package                             Purpose
  ----------------------------------- -----------------------------------
  `gcc-c++`                           C++ compiler

  `cmake`                             Configures the project build

  `make`                              Build tool used by the generated
                                      Makefiles

  `qt6-qtbase-devel`                  Qt 6 Widgets headers and
                                      development tools, including Qt's
                                      MOC

  `libcurl-devel`                     libcurl headers and linker files

  `pkgconf-pkg-config`                Helps build tools locate installed
                                      libraries

  `iproute`                           Provides the `ip` command used to
                                      detect the active interface

  `iputils`                           Provides the `ping` command used
                                      for latency and jitter
  -----------------------------------------------------------------------

## 2. Get the source code

If you already have the project folder, skip this step.

Move into the project directory:

``` bash
cd ~/.AI/NETSPEED
```

The project directory should contain at least:

``` text
NETSPEED/
├── CMakeLists.txt
├── main.cpp
└── build/              # Created during compilation
```

If your project is stored somewhere else, replace `~/.AI/NETSPEED` in
the commands below with its actual path.

## 3. Configure the project with CMake

From the project root, run:

``` bash
cmake -S . -B build
```

This creates or configures the `build` directory and checks that the
required Qt 6 and libcurl development files are available.

### If CMake reports that the build directory belongs to another source path

This can happen if the project folder was moved or copied. Remove only
the generated build directory, then configure again:

``` bash
rm -rf build
cmake -S . -B build
```

**Warning:** `rm -rf build` deletes generated build files in the
project's `build` directory. Run it from the NETSPEED project root and
make sure you do not have source files stored inside `build`.

## 4. Compile NETSPEED

Build the application:

``` bash
cmake --build build -j"$(nproc)"
```

CMake compiles the C++ source and links the application. The
`-j"$(nproc)"` option allows the build to use the available CPU cores.

If compilation succeeds, look for the executable inside the `build`
directory. With the usual CMake executable target name, it will be:

``` text
build/NETSPEED
```

If your `CMakeLists.txt` defines a different executable target name, use
that target's generated executable name instead.

## 5. Run NETSPEED

From the project root:

``` bash
./build/NETSPEED
```

If the executable has a different name, replace `NETSPEED` with the
actual filename shown in `build/`.

You can also run it from Konsole while using KDE Plasma.

## 6. Optional: create a simple terminal launcher

To run NETSPEED using the `netspeed` command:

``` bash
mkdir -p ~/.local/bin
```

Create the launcher:

``` bash
cat > ~/.local/bin/netspeed <<'EOF'
#!/usr/bin/env bash
APP="$HOME/.AI/NETSPEED/build/NETSPEED"

if [[ ! -x "$APP" ]]; then
    echo "NETSPEED executable not found. Build the project first."
    exit 1
fi

exec "$APP" "$@"
EOF
```

Make it executable:

``` bash
chmod +x ~/.local/bin/netspeed
```

If `~/.local/bin` is not already in your PATH, add it for Bash:

``` bash
echo 'export PATH="$HOME/.local/bin:$PATH"' >> ~/.bashrc
source ~/.bashrc
```

Now launch the application with:

``` bash
netspeed
```

This launcher assumes the project is located at `~/.AI/NETSPEED`. Edit
the `APP` path in the launcher if your project is stored elsewhere.

## How the speed test works

NETSPEED performs the following checks when you press **START SPEED
TEST**:

1.  **Internet provider:** requests the organization/provider text from
    `https://ipinfo.io/org`.
2.  **Network interface:** runs `ip route get 1.1.1.1` and reads the
    interface following the `dev` field.
3.  **Ping and jitter:** runs `ping -n -c 5 -W 2 1.1.1.1`. It reads the
    summary and displays the average round-trip time and the reported
    standard deviation as jitter.
4.  **Download:** downloads 25,000,000 bytes from Cloudflare's
    speed-test endpoint.
5.  **Upload:** posts 10,000,000 bytes to Cloudflare's upload endpoint.
6.  **Display:** converts the transfer rate to megabits per second
    (Mbps) and displays the results in the application.

The speed-test endpoints and IP information service require an internet
connection. Results can vary with Wi-Fi signal, network congestion,
server conditions, VPN use, and other traffic on the connection.

## Troubleshooting

### `Could NOT find Qt6` or Qt Widgets errors

Install the Qt 6 development package:

``` bash
sudo dnf5 install qt6-qtbase-devel
```

Then configure and build again:

``` bash
cmake -S . -B build
cmake --build build -j"$(nproc)"
```

### `curl/curl.h: No such file or directory`

Install libcurl development files:

``` bash
sudo dnf5 install libcurl-devel
```

Then rebuild:

``` bash
cmake --build build -j"$(nproc)"
```

### `ping: command not found`

Install `iputils`:

``` bash
sudo dnf5 install iputils
```

### `ip: command not found`

Install `iproute`:

``` bash
sudo dnf5 install iproute
```

### Speed test fails or shows unavailable values

-   Confirm that the computer has internet access.
-   Check whether a firewall, proxy, VPN, or network policy is blocking
    the test endpoints.
-   Try again later; the remote test service may be temporarily
    unavailable.
-   Ping results may be unavailable if ICMP traffic is blocked.
-   ISP detection depends on the `ipinfo.io` service being reachable.

### The application does not open

Run it from Konsole to see error messages:

``` bash
cd ~/.AI/NETSPEED
./build/NETSPEED
```

Check that the executable exists:

``` bash
ls -l build/
```

## Clean rebuild

To remove generated build output and compile from a clean CMake
configuration:

``` bash
cd ~/.AI/NETSPEED
rm -rf build
cmake -S . -B build
cmake --build build -j"$(nproc)"
```

## Notes

-   NETSPEED is a network speed-testing utility, not a guarantee of the
    exact speed offered by an internet service provider.
-   Download and upload tests transfer real data and may consume network
    bandwidth.
-   The current implementation uses Cloudflare's public speed-test
    endpoints and `ipinfo.io`; their availability and policies are
    controlled by those services.
-   The application uses Qt 6 Widgets and is intended to run as a
    desktop GUI application in KDE Plasma.
-   This README documents the current implementation. It does not claim
    support for Windows, macOS, GNOME-specific integration, or other
    desktop environments.

## License

Add your chosen open-source license here before publishing or
distributing the project. No license is assumed by this README.

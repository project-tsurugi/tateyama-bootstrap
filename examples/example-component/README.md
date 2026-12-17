# example-component

A minimal additional component, to check how the server loads additional libraries.

## What it does

When the server loads this library, a tateyama resource with ID `10000` is added to the server.
The resource writes logs starting with `example_component:` at INFO level when it is set up, started, and shut down.

## Build and install

Build tateyama-bootstrap with `-DINSTALL_EXAMPLES=ON`, and install it into the Tsurugi installation directory:

```sh
cmake -DINSTALL_EXAMPLES=ON -DCMAKE_INSTALL_PREFIX=<Tsurugi installation directory> ...
cmake --build . --target install
```

The following files are installed under the installation directory:

* `lib/libtsurugi-example-component.so` - the additional library
* `share/tsurugi/defaults/example-component.ini` - the default configuration file, whose `dev_additional_library` refers to the library above

The example is installed as part of the CMake component `Examples`.
To install only the example from an existing build directory (for example, the one used by the Tsurugi installer), enable `INSTALL_EXAMPLES`, build the example, and install the component:

```sh
cmake -DINSTALL_EXAMPLES=ON .
cmake --build . --target example-component
cmake --install . --component Examples
```

## Run

Start the Tsurugi server of that installation as usual (for example, `tgctl start`).
The library is loaded automatically, and the server log shows lines like the following:

```
example_component: setup, id=10000, message=hello
example_component: start, id=10000, message=hello
example_component: shutdown, id=10000
```

## Configuration

The message in the log is given by `message` in the `[example_component]` section (default: `hello`).
To change it, write it in `tsurugi.ini`:

```ini
[example_component]
message=world
```

## Tips

* To check that the default configuration file is installed, run `tgctl config defaults --show-dev`. It shows the `[example_component]` section including `dev_additional_library`.
* To disable the library without uninstalling it, clear `dev_additional_library` in `tsurugi.ini`:

  ```ini
  [example_component]
  dev_additional_library=
  ```

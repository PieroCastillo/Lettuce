# Requirements

- Vulkan SDK
- xmake
- Toolchain with C++ 23 support

## Step 1
Clone the repository.
```cmd
git clone --recurse-submodules https://github.com/PieroCastillo/Lettuce.git
git submodule update --init --recursive
```
## Step 2
Build with xmake.
```cmd
xmake
```

For debug you can use:
```cmd
xmake f --mode=debug --san=asan
```

## Step 3 (optional)
If Vulkan-headers are not updated, you can use:
```cmd
xmake repo --add piero-xmake-repo https://github.com/PieroCastillo/xmake-repo.git
xmake repo -u
xmake q -y --upgrade
```
#include <types.h>
#include <vga.h>
#include <tty.h>
#include <string.h>
#include <cpu.h>
#include <debug.h>
#include <cpuid.h>
#include <multiboot.h>
#include <memory.h>
#include <math.h>
#include <test.h>
#include <serial.h>
#include <segmentation.h>
#include <interrupt.h>
#include <lapic.h>
#include <bitmap.h>
#include <frame_alloc.h>
#include <paging.h>
#include <kernel_map.h>
#include <multiboot.h>
#include <list.h>
#include <kmalloc.h>
#include <acpi.h>
#include <ioapic.h>
#include <smp.h>
#include <percpu.h>
#include <ipm.h>
#include <atomic.h>
#include <addr_space.h>
#include <proc.h>
#include <sched.h>
#include <syscalls.h>
#include <disk.h>
#include <initrd.h>
#include <fs.h>
#include <memdisk.h>
#include <ustar.h>
#include <vfs.h>
#include <elf.h>
#include <rw_lock.h>
#include <error.h>
#include <spinlock.h>

// Execute all the tests in the kernel.
void test_kernel(void) {
    LOG("Running tests:\n");
    vga_test();
    mem_test();
    str_test();
    math_test();
    tty_test();
    cpu_test();
    serial_test();
    segmentation_test();
    interrupt_test();
    lapic_test();
    bitmap_test();
    frame_alloc_test();
    paging_test();
    multiboot_test();
    list_test();
    kmalloc_test();
    ioapic_test();
    smp_test();
    percpu_test();
    ipm_test();
    atomic_test();
    addr_space_test();
    proc_test();
    sched_test();
    syscall_test();
    disk_test();
    memdisk_test();
    ustar_test();
    vfs_test();
    elf_test();
    rwlock_test();
    error_test();
    spinlock_test();

    print_test_summary();
}

// Resign from the BSP role, that is clear the BSP bit in to the
// IA32_APIC_BASE_MSR. The reason is that this bit inhibit any INIT IPI on the
// BSP which makes it impossible to execute init_aps test from APs.
static void resign_bsp(void) {
    uint32_t const IA32_APIC_BASE_MSR = 0x1B;
    uint64_t const msr = read_msr(IA32_APIC_BASE_MSR);
    // Bit 8 indicates if the cpu is BSP or not. It is R/W.
    write_msr(IA32_APIC_BASE_MSR, msr & (~(1 << 8)));
}

// Function to demonstrate file operations
void demonstrate_file_operations(void) {
    tty_printf("🗂️  RUNNING FILE SYSTEM DEMONSTRATION:\n");
    tty_printf("=====================================\n");
    
    // Check if we have an initrd (initial ramdisk with files)
    struct disk *initrd_disk = get_initrd_disk();
    if (initrd_disk == NULL) {
        tty_printf("❌ No initrd found - cannot demo file operations\n");
        tty_printf("💡 To enable file operations:\n");
        tty_printf("   1. Create files: echo 'Hello World!' > test.txt\n");
        tty_printf("   2. Create TAR: tar -cf initrd.tar test.txt\n");
        tty_printf("   3. Add to QEMU: qemu-system-i386 -kernel kernel.bin -initrd initrd.tar\n");
        tty_printf("\n");
        return;
    }
    
    tty_printf("✅ Found initrd disk! Attempting to mount...\n");
    
    // Try to mount the initrd
    if (!vfs_mount(initrd_disk, "/")) {
        tty_printf("❌ Failed to mount initrd\n");
        return;
    }
    
    tty_printf("✅ Successfully mounted initrd at /\n");
    
    // Try to open a file (if it exists)
    struct file *test_file = vfs_open("/test.txt");
    if (test_file != NULL) {
        tty_printf("✅ Found and opened /test.txt\n");
        
        // Read from the file
        char buffer[256];
        size_t bytes_read = vfs_read(test_file, 0, (uint8_t*)buffer, sizeof(buffer) - 1);
        buffer[bytes_read] = '\0';  // Null terminate
        
        tty_printf("📖 File contents (%u bytes): '%s'\n", bytes_read, buffer);
        
        // Close the file
        vfs_close(test_file);
        tty_printf("✅ Closed file\n");
    } else {
        tty_printf("❌ No /test.txt found in initrd\n");
        tty_printf("💡 Create one with: echo 'Hello from file!' > test.txt\n");
    }
    
    tty_printf("\n");
}

void kernel_main(void) {
    // At this point paging is enabled, we are in higher half addresses,
    // interrupts are initialized, percpu variables of the current cpu are
    // initialized and usable. Other cpus are still sleeping.

    // === HELLO WORLD FROM KERNEL! ===
    tty_printf("\n");
    tty_printf("=========================================\n");
    tty_printf("🎉 HELLO WORLD FROM YOUR CUSTOM KERNEL! 🎉\n");
    tty_printf("=========================================\n");
    tty_printf("Kernel successfully booted and running!\n");
    tty_printf("Welcome to your x86 operating system!\n");
    tty_printf("=========================================\n");
    tty_printf("\n");

    // === DEMONSTRATE FILE SYSTEM OPERATIONS ===
    tty_printf("🗂️  DEMONSTRATING FILE SYSTEM OPERATIONS:\n");
    tty_printf("------------------------------------------\n");
    
    // Note: This kernel uses USTAR (TAR) file system
    // Real file operations will work once a TAR archive is mounted
    tty_printf("📁 File System Capabilities:\n");
    tty_printf("   ✅ Open files: vfs_open(filename)\n");
    tty_printf("   ✅ Read files: vfs_read(file, offset, buffer, size)\n");
    tty_printf("   ✅ Write files: vfs_write(file, offset, buffer, size)\n");
    tty_printf("   ✅ Close files: vfs_close(file)\n");
    tty_printf("   ✅ Delete files: vfs_delete(filename)\n");
    tty_printf("   ✅ Mount disks: vfs_mount(disk, path)\n");
    tty_printf("\n");
    
    tty_printf("💡 To perform actual file operations:\n");
    tty_printf("   1. Create a TAR archive with files\n");
    tty_printf("   2. Mount it as initrd\n");
    tty_printf("   3. Use VFS functions to manipulate files\n");
    tty_printf("\n");

    // Parse ACPI tables.
    acpi_init();

    // Parsing the ACPI tables gave us the number of cpus on the system. We can
    // now proceed to allocate percpu areas for the Application Processor(s).
    allocate_aps_percpu_areas();

    // Allocate the final GDT (containing all percpu + tss segments and user
    // segments) and switch to it.
    init_final_gdt();

    // Setup the BSP's TSS.
    setup_tss();

    // Initialize LAPIC and IOAPIC.
    init_lapic();
    init_ioapic();

    // Calibrate the lapic timer frequency.
    calibrate_timer();

    // Disable the BSP bit on the current cpu. The reason is that this bit
    // inhibit any INIT IPI on the BSP which makes it impossible to execute
    // init_aps test from APs.
    resign_bsp();

    // Initialize IPM mechanism before waking the APs up so that they can use
    // it ASAP.
    init_ipm();

    // Wake up Application Processors.
    init_aps();

    // Initialize the Virtual File System. This must be done before running the
    // tests.
    init_vfs();

    // Demonstrate file system operations
    demonstrate_file_operations();

    // Run tests.
    test_kernel();
}

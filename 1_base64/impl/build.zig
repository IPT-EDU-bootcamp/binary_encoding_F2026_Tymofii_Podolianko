const std = @import("std");

pub fn build(b: *std.Build) void {
    const target = b.standardTargetOptions(.{});
    const optimize = b.standardOptimizeOption(.{});
    const zargs = b.dependency("zargs", .{});
    const options = b.addOptions();
    options.addOption(comptime_int, "LINE_LENGTH", 76);
    options.addOption([]const u8, "FILENAME_EXTENSION", ".base64");
    const options_module = options.createModule();
    const exe = b.addExecutable(.{
        .name = "base64",
        .root_module = b.createModule(
            .{
                .root_source_file = b.path("src/main.zig"),
                .target = target,
                .optimize = optimize,
                .imports = &.{
                    .{
                        .name = "zargs",
                        .module = zargs.module("zargs"),
                    },
                    .{
                        .name = "configuration",
                        .module = options_module,
                    },
                },
            },
        ),
    });
    b.installArtifact(exe);
    const run_step = b.step("run", "Run the app");
    const run_cmd = b.addRunArtifact(exe);
    run_step.dependOn(&run_cmd.step);
    run_cmd.step.dependOn(b.getInstallStep());
    if (b.args) |args| {
        run_cmd.addArgs(args);
    }
    const exe_tests = b.addTest(.{
        .root_module = exe.root_module,
    });
    const run_exe_tests = b.addRunArtifact(exe_tests);
    const test_step = b.step("test", "Run tests");
    test_step.dependOn(&run_exe_tests.step);
}

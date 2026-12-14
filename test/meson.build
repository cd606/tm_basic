if build_machine.system() == 'linux'
    subdir('tsc_clock_test')
    subdir('low_latency_bench')
    if have_moodycamel_executor
        subdir('moodycamel_executor_test')
    endif
    if have_hwloc_cpu_allocator
        subdir('hwloc_cpu_allocator_test')
        subdir('cpu_cross_process_test')
        subdir('common_flow_utils_cpu_bind_test')
    endif
    subdir('simple_graph_bench')
    subdir('bunch_throughput_bench')
    subdir('chain_writer_loop_test')
    subdir('executor_bench')
endif

subdir('cpu_bind_string_test')
subdir('realtime_shutdown_test')

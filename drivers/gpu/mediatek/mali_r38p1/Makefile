# SPDX-License-Identifier: GPL-2.0-only

KO_CODE_PATH := $(src)

ccflags-y += \
	-DMALI_CUSTOMER_RELEASE=1 \
	-DMALI_USE_CSF=0 \
	-DMALI_KERNEL_TEST_API=0 \
	-DMALI_UNIT_TEST=0 \
	-DMALI_COVERAGE=0 \
	-DMALI_RELEASE_NAME='"r38p1-01eac0"' \
	-DMALI_JIT_PRESSURE_LIMIT_BASE=1 \
	-DMALI_INCREMENTAL_RENDERING_JM=0 \
	-DMALI_KBASE_BUILD \
	-DCONFIG_MALI_MTK_ATOM_FRAME_NR=1 \
	-DMALI_KBASE_PLATFORM_PATH=platform/devicetree \
	-I$(KO_CODE_PATH) \
	-I$(KO_CODE_PATH)/include \
	-I$(KO_CODE_PATH)/backend/gpu \
	-I$(KO_CODE_PATH)/platform/devicetree \
	-I$(srctree)/drivers/dma-buf/heaps

obj-$(CONFIG_MALI_MIDGARD) += mali_kbase.o

mali_kbase-y := \
	mali_kbase_cache_policy.o \
	mali_kbase_ccswe.o \
	mali_kbase_mem.o \
	mali_kbase_mem_pool_group.o \
	mali_kbase_native_mgm.o \
	mali_kbase_ctx_sched.o \
	mali_kbase_gpuprops.o \
	mali_kbase_pm.o \
	mali_kbase_config.o \
	mali_kbase_kinstr_prfcnt.o \
	mali_kbase_vinstr.o \
	mali_kbase_hwcnt.o \
	mali_kbase_hwcnt_gpu.o \
	mali_kbase_hwcnt_gpu_narrow.o \
	mali_kbase_hwcnt_types.o \
	mali_kbase_hwcnt_virtualizer.o \
	mali_kbase_hwcnt_watchdog_if_timer.o \
	mali_kbase_softjobs.o \
	mali_kbase_hw.o \
	mali_kbase_debug.o \
	mali_kbase_gpu_memory_debugfs.o \
	mali_kbase_gator_api.o \
	mali_kbase_mem_linux.o \
	mali_kbase_core_linux.o \
	mali_kbase_mem_profile_debugfs.o \
	mali_kbase_disjoint_events.o \
	mali_kbase_debug_mem_view.o \
	mali_kbase_debug_mem_zones.o \
	mali_kbase_smc.o \
	mali_kbase_mem_pool.o \
	mali_kbase_mem_pool_debugfs.o \
	mali_kbase_debugfs_helper.o \
	mali_kbase_strings.o \
	mali_kbase_as_fault_debugfs.o \
	mali_kbase_regs_history_debugfs.o \
	mali_kbase_dvfs_debugfs.o \
	mali_power_gpu_frequency_trace.o \
	mali_kbase_trace_gpu_mem.o \
	mali_kbase_pbha.o \
	mali_kbase_jm.o \
	mali_kbase_hwcnt_backend_jm.o \
	mali_kbase_hwcnt_backend_jm_watchdog.o \
	mali_kbase_dummy_job_wa.o \
	mali_kbase_debug_job_fault.o \
	mali_kbase_event.o \
	mali_kbase_jd.o \
	mali_kbase_jd_debugfs.o \
	mali_kbase_js.o \
	mali_kbase_js_ctx_attr.o \
	mali_kbase_kinstr_jm.o \
	mali_kbase_fence_ops.o \
	mali_kbase_dma_fence.o \
	mali_kbase_fence.o \
	mali_kbase_sync_file.o \
	mali_kbase_sync_common.o \
	context/mali_kbase_context.o \
	context/backend/mali_kbase_context_jm.o \
	debug/mali_kbase_debug_ktrace.o \
	debug/backend/mali_kbase_debug_ktrace_jm.o \
	device/mali_kbase_device.o \
	device/mali_kbase_device_hw.o \
	device/backend/mali_kbase_device_jm.o \
	device/backend/mali_kbase_device_hw_jm.o \
	gpu/mali_kbase_gpu.o \
	gpu/backend/mali_kbase_gpu_fault_jm.o \
	mmu/mali_kbase_mmu.o \
	mmu/mali_kbase_mmu_hw_direct.o \
	mmu/mali_kbase_mmu_mode_aarch64.o \
	mmu/backend/mali_kbase_mmu_jm.o \
	thirdparty/mali_kbase_mmap.o \
	tl/mali_kbase_timeline.o \
	tl/mali_kbase_timeline_io.o \
	tl/mali_kbase_tlstream.o \
	tl/mali_kbase_tracepoints.o \
	tl/backend/mali_kbase_timeline_jm.o \
	backend/gpu/mali_kbase_cache_policy_backend.o \
	backend/gpu/mali_kbase_gpuprops_backend.o \
	backend/gpu/mali_kbase_irq_linux.o \
	backend/gpu/mali_kbase_js_backend.o \
	backend/gpu/mali_kbase_pm_backend.o \
	backend/gpu/mali_kbase_pm_driver.o \
	backend/gpu/mali_kbase_pm_metrics.o \
	backend/gpu/mali_kbase_pm_ca.o \
	backend/gpu/mali_kbase_pm_always_on.o \
	backend/gpu/mali_kbase_pm_coarse_demand.o \
	backend/gpu/mali_kbase_pm_policy.o \
	backend/gpu/mali_kbase_time.o \
	backend/gpu/mali_kbase_l2_mmu_config.o \
	backend/gpu/mali_kbase_clk_rate_trace_mgr.o \
	backend/gpu/mali_kbase_instr_backend.o \
	backend/gpu/mali_kbase_jm_as.o \
	backend/gpu/mali_kbase_debug_job_fault_backend.o \
	backend/gpu/mali_kbase_jm_hw.o \
	backend/gpu/mali_kbase_jm_rb.o \
	platform/devicetree/mali_kbase_config_devicetree.o \
	platform/devicetree/mali_kbase_config_platform.o \
	platform/devicetree/mali_kbase_runtime_pm.o \
	platform/devicetree/mali_kbase_clk_rate_trace.o

mali_kbase-$(CONFIG_DEBUG_FS) += mali_kbase_pbha_debugfs.o
mali_kbase-$(CONFIG_MALI_DEVFREQ) += backend/gpu/mali_kbase_devfreq.o
mali_kbase-$(CONFIG_DEVFREQ_THERMAL) += \
	ipa/mali_kbase_ipa_simple.o \
	ipa/mali_kbase_ipa.o \
	ipa/backend/mali_kbase_ipa_counter_jm.o \
	ipa/backend/mali_kbase_ipa_counter_common_jm.o
ifeq ($(CONFIG_DEBUG_FS),y)
mali_kbase-$(CONFIG_DEVFREQ_THERMAL) += ipa/mali_kbase_ipa_debugfs.o
endif

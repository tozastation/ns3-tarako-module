# -*- Mode: python; py-indent-offset: 4; indent-tabs-mode: nil; coding: utf-8; -*-

def build(bld):
    module = bld.create_ns3_module(
        'tarako',
        ['core', 'network', 'mobility', 'propagation', 'spectrum', 'energy', 'lr-wpan', 'lorawan'],
    )
    module.source = [
        'model/csv.cc',
        'model/group_node.cc',
        'model/logger.cc',
        'model/payload.cc',
        'model/tarako-application.cc',
        'model/tracer.cc',
        'model/util.cc',
        'helper/tarako-helper.cc',
    ]

    module_test = bld.create_ns3_module_test_library('tarako')
    module_test.source = [
        'test/tarako-test-suite.cc',
    ]

    headers = bld(features='ns3header')
    headers.module = 'tarako'
    headers.source = [
        'model/const.h',
        'model/csv.h',
        'model/garbage_station.h',
        'model/group_node.h',
        'model/logger.h',
        'model/node_info.h',
        'model/payload.h',
        'model/tarako-application.h',
        'model/tracer.h',
        'model/util.h',
        'helper/tarako-helper.h',
    ]

    if bld.env.ENABLE_EXAMPLES:
        bld.recurse('examples')

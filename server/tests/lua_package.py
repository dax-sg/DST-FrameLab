"""Expose the two packaged Lua chunks to the in-memory DST test fixtures."""
def plugin_chunk(entry):
    runtime = entry.with_name("framelab_runtime.lua").read_bytes()
    return (b"local function controller(...)\n"+runtime+
            b"\nend\nlocal function entrypoint(...)\n"+entry.read_bytes()+
            b'\nend\nfunction load_plugin(ctx)\n'
            b'  ctx.import=function(name)\n'
            b'    assert(name=="framelab_runtime.lua")\n'
            b'    return controller(ctx)\n'
            b'  end\n  return entrypoint(ctx)\nend\n')

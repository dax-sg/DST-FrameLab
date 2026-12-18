local cache_load, cache_store = ...
local loader = kleiloadlua
kleiloadlua = function(path, ...)
 local fn = loader(path, ...)
 if path ~= 'scripts/translator.lua' or type(fn) ~= 'function' then return fn end
 return function(...)
  local result = fn(...)
  local original = Translator.LoadPOFile
  local converter = Translator.ConvertEscapeCharactersToRaw
  Translator.LoadPOFile = function(self, fname, lang)
   local resolved = resolvefilepath(fname)
   local same_converter = self.ConvertEscapeCharactersToRaw == converter
   local cached = same_converter and resolved and type(lang)=='string' and cache_load(resolved, lang, fname)
   if cached then
    local ok, strings = pcall(cached)
    if ok and type(strings)=='table' then
     self.languages[lang] = strings; self.defaultlang = lang; return
    end
   end
   local r = original(self, fname, lang)
   local strings = self.languages[lang]
   if same_converter and resolved and type(lang)=='string' and type(strings)=='table' then
    local parts = {'return {'}
    local serializable = true
    for k,v in pairs(strings) do
     if type(k)~='string' or type(v)~='string' then serializable=false; break end
     parts[#parts+1] = string.format('[%q]=%q,', k, v)
    end
    if serializable then
     parts[#parts+1]='}'
     local compiled = loadstring(table.concat(parts,'\n'), '=po_cache')
     if compiled then cache_store(resolved, lang, fname, compiled) end
    end
   end
   return r
  end
  return result
 end
end

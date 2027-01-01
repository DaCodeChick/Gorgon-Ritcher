-- Requests time.read but the host policy withholds it; the denied call fails only this context.
function tide_probe()
  return host.time()
end

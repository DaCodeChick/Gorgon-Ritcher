-- Deliberately raises a runtime error to demonstrate isolated failure handling.
function faulty_probe()
  error("fault probe triggered")
end

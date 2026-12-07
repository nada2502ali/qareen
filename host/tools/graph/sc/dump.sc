importCpg("/downloads/qareen-head.cpg")
import java.io._
def w(name: String, rows: Iterator[String]) = { val f = new PrintWriter("/downloads/cpg-dump/" + name); rows.foreach(f.println); f.close() }
def site(c: io.shiftleft.codepropertygraph.generated.nodes.Call) =
  c.name + "\t" + c.method.name + "\t" + c.method.filename + ":" + c.lineNumber.getOrElse(0) + "\t" + c.argument.code.l.mkString("|")
// 1. hardware / peripheral API calls
w("hw.tsv", cpg.call.name("(?i).*(spi|i2c|uart|gpio|adc|ledc|gptimer|rmt|dma|mcpwm|sdmmc|twai|i2s|pcnt|usb_serial|touch).*").map(site).l.iterator)
// 2. lock / critical section
w("locks.tsv", cpg.call.name("(?i).*(lock|unlock|critical|mutex|semaphore|suspend|resume|atomic).*").map(site).l.iterator)
// 3. file / storage / nvs
w("files.tsv", cpg.call.name("(?i)(fopen|open|fwrite|fread|fclose|fprintf|fputs|fgets|nvs_open|nvs_set_.*|nvs_get_.*|nvs_commit|nvs_erase.*|remove|unlink|rename|esp_vfs.*|ff_.*|hb_hal_storage.*)").map(site).l.iterator)
// 4. allocation
w("alloc.tsv", cpg.call.name("(?i)(malloc|calloc|realloc|free|strdup|heap_caps_malloc|heap_caps_calloc|heap_caps_realloc|heap_caps_free|pvPortMalloc|vPortFree)").map(site).l.iterator)
// 5. globals and statics by name
w("idents.tsv", cpg.identifier.name("(s_|g_).*").map(i => i.name + "\t" + i.method.name + "\t" + i.method.filename + ":" + i.lineNumber.getOrElse(0)).l.iterator)
// 6. every function definition with its file, to map owners
w("methods.tsv", cpg.method.isExternal(false).filterNot(_.name.startsWith("<")).map(m => m.name + "\t" + m.filename + ":" + m.lineNumber.getOrElse(0)).l.iterator)
println("done")

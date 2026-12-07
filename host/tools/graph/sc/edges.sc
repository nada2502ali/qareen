importCpg("/downloads/qareen-head.cpg")
import java.io._
val f = new PrintWriter("/downloads/cpg-dump/edges.tsv")
cpg.call.l.foreach { c =>
  val cm = c.method
  if (cm != null && cm.filename != "<empty>") {
    val callees = c.callee.l
    if (callees.isEmpty) f.println(cm.name + "\t" + cm.filename + "\t" + c.name + "\t?")
    else callees.foreach(cal => f.println(cm.name + "\t" + cm.filename + "\t" + cal.name + "\t" + cal.filename))
  }
}
f.close()
println("edges written")

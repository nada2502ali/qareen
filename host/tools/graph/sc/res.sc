importCpg("/downloads/qareen-head.cpg")
import java.io._
val f = new PrintWriter("/downloads/cpg-dump/resources.tsv")
val pat = "(?i)(spi_.*|esp_lcd_new_panel_io_spi|i2c_.*|gpio_.*|adc_.*|uart.*|nvs_.*|fopen|fclose|fwrite|fread|rename|remove|mkdir|esp_vfs_fat.*|ff_.*|xSemaphore.*|xTaskCreate|vTaskDelay|malloc|calloc|realloc|free|strdup|heap_caps_.*|esp_wifi_.*|esp_netif_.*|esp_event_.*|hb_hal_radio_(acquire|release)|hb_lock_.*|hb_gate_check.*|hb_effect_run.*|esp_timer_get_time|esp_read_mac|esp_lcd_new_panel.*|ledc_.*|gptimer_.*|rmt_.*)"
cpg.call.name(pat).l.foreach { c =>
  val m = c.method
  if (m != null && m.filename != "<empty>")
    f.println(c.name + "\t" + m.name + "\t" + m.filename + ":" + c.lineNumber.getOrElse(0) + "\t" + c.argument.code.l.mkString("|"))
}
f.close(); println("resources written")

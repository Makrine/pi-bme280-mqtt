#include "../include/bme280.h"
#include <stdio.h>
#include <unistd.h>
#include <string.h>
#include <getopt.h>
#include "../include/cmdline.h"
#include <mosquitto.h>

#define GETOPT // Comment this line to disable options parsing

/* Callback called when the client receives a CONNACK message from the broker. */
void on_connect(struct mosquitto *mosq, void *obj, int reason_code)
{
  /* Print out the connection result.*/
  printf("\33[2K\rMQTT: %s\n", mosquitto_connack_string(reason_code));
  if(reason_code != 0){
    mosquitto_destroy(mosq);
    *(int*)obj = MOSQ_ERR_INVAL;
  }
  else {
    *(int*)obj = MOSQ_ERR_SUCCESS;
  }
}

int main(int argc, char* argv[]) {

  /* default values, overwritten by options */
  const char* _clientid      =    NULL;
  const char* _password      =    NULL;
  const char* _host          =    "broker.local";
  int _port                  =    1883;
  const char* _topic         =    "tele/3dprinter/SENSOR";
  int _publish_interval      =    1;
  const char* _lwt           =    "3dprinter/LWT";

  bool monitor = false;

#ifdef GETOPT
  /* options parsing */
  struct gengetopt_args_info args_info;
  struct cmdline_parser_params *params;

  /* initialize the parameters structure */
  params = cmdline_parser_params_create();
  params->check_required = 0;

  /* let's call our cmdline parser */
  if (cmdline_parser_ext (argc, argv, &args_info, params) != 0)
    return 1;

  if ( !args_info.monitor_given ) {
    if ( access(args_info.config_file_arg, R_OK) == 0  || args_info.config_file_given) {
      // call config file parser
      printf("Parsing config file %s\n", args_info.config_file_arg);
      params->initialize = 0;
      if (cmdline_parser_config_file
          (args_info.config_file_arg, &args_info, params) != 0)
        return 1;
    }
  }
  if ( cmdline_parser_required(&args_info, argv[0]) != 0 ) {
    return 1;
  }

  if ( args_info.user_given )
     _clientid = args_info.user_arg;
  if ( args_info.pass_given )
     _password = args_info.pass_arg;
  if ( args_info.host_given )
     _host = args_info.host_arg;
  if ( args_info.port_given )
     _port = args_info.port_arg;
  if ( args_info.topic_given )
     _topic = args_info.topic_arg;
  if ( args_info.interval_given )
     _publish_interval = args_info.interval_arg;
  if ( args_info.lwt_given )
     _lwt = args_info.lwt_arg;
  if ( args_info.monitor_given )
    monitor = true;
  if ( !args_info.monitor_given && !args_info.host_given ) {
    monitor = true;
    cmdline_parser_print_help();
  }
#endif

  int rc = MOSQ_ERR_INVAL;
  struct mosquitto * mosq;

  mosquitto_lib_init();

  mosq = mosquitto_new(_clientid, true, &rc);

  mosquitto_username_pw_set(mosq,_clientid,_password);
  mosquitto_will_set(mosq, _lwt, 7, "Offline", 0, true);
  mosquitto_connect_callback_set(mosq, on_connect);

  if ( !monitor ) {
    rc = mosquitto_connect(mosq, _host, _port, 60);
    mosquitto_loop_start(mosq);
    if(rc == MOSQ_ERR_SUCCESS){
      mosquitto_publish(mosq, NULL, _lwt, 6, "Online", 0, true);
    }
  }

  int status = bme280_init();

  if(status != 0) {
    return -1;
  }
  printf("Press Ctrl-C to exit.\n");
  while(1) {
    bme280_data_t data = bme280_readVal();

    char buffer[128];
    snprintf(buffer, sizeof(buffer), "{\"BME280\":{\"Temperature\":%.2f,\"Humidity\":%.2f, \"Pressure\": %.2f}}", data.temp, data.humidity, data.pressure);
    printf("{\"temperature\":%.2f,\"humidity\":%.2f, \"pressure\": %.2f}\033[0K\r", data.temp, data.humidity, data.pressure);
    fflush(stdout);
    if(rc == MOSQ_ERR_SUCCESS ) {
      int rc_pub = mosquitto_publish(mosq, NULL, _topic, strlen(buffer), buffer, 0, false);
      if (rc_pub != MOSQ_ERR_SUCCESS ) {
        printf("Client could not publish! Error Code: %d : %s\nReconnecting...\n", rc_pub,mosquitto_strerror(rc_pub));
        mosquitto_reconnect_async(mosq);
      }
    }
    sleep(_publish_interval);
  }
  if(rc == MOSQ_ERR_SUCCESS) {
    mosquitto_disconnect(mosq);
    mosquitto_destroy(mosq);
  }

  mosquitto_lib_cleanup();
  
  return 0;
}

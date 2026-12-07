export type SdState =
  | 'INITIALIZING' | 'READY' | 'WARNING' | 'SAFE_HOLD' | 'RECOVERY_PENDING'
  | 'RECOVERY_VALIDATION' | 'AWAITING_ACK' | 'SHUTDOWN';

export interface SupStatus {
  sensor_pid: number; ctl_pid: number; sensor_alive: number; ctl_alive: number; latched: number;
  restart_pending: number; sensor_restarts: number; ctl_restarts: number; sensor_failures: number;
  failures_in_window: number; max_restarts: number; window_ms: number; last_backoff_ms: number;
  hang_detections: number; last_action: string;
}

export interface Status {
  type: 'status';
  gw_ms?: number;
  ctl_alive: boolean;
  state?: SdState;
  sensor_link?: number; sensor_down?: number; latched?: number; infusing?: number;
  last_vresult?: string; last_reason?: string; last_reason_text?: string; last_rule?: number;
  valid_run?: number; validation_target?: number; seq?: number;
  flow_a_milli?: number; flow_b_milli?: number; flags?: number;
  pump_rate_milli?: number; rate_milli?: number; vtbi_milli?: number; delivered_ul?: number;
  now_ms?: number; last_valid_ms?: number; started_ms?: number; samples_total?: number;
  doses_accepted?: number; doses_rejected?: number; last_event_id?: number; cycles?: number;
  overruns?: number; watchdog_trips?: number; ctl_pid?: number;
  rejected?: Record<string, number>;
  sup_alive: boolean;
  sup?: SupStatus;
}

export interface SdEvent {
  id: number; t_ms: number; type: string; from: string; to: string; reason: string;
  reason_text: string; rule: number; seq: number; flow_milli: number; value_milli: number; detail: string;
}

export interface Link { state: 'up' | 'down' | 'connecting'; since: number; detail: string; attempts: number }

export interface Reply { type: 'reply'; cmd: string; result: 'ACCEPTED' | 'REJECTED'; reason: string; source?: string }

/** One chart point, timestamped with the controller clock (now_ms). */
export interface Sample { t: number; a: number; b: number; pump: number }

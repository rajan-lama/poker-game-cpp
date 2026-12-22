import { useEffect, useRef } from 'react';

export default function EventLog({ lines }) {
  const end = useRef(null);
  useEffect(() => {
    end.current?.scrollIntoView?.({ block: 'nearest' });
  }, [lines.length]);
  return (
    <div className="log" aria-live="polite">
      {lines.map((line) => (
        <div key={line.seq} className="log-line">{line.text}</div>
      ))}
      <div ref={end} />
    </div>
  );
}
